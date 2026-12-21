#include <Arduino.h>
#include <Preferences.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include "TreeState.h"
#include "PanelRender.h"
#include "TreeLink.h"

using namespace TreePanel;
constexpr char PanelFirmwareVersion[] = "0.1.0";
State tree;
TreeLink receiver;
bool linkMode=false, linkTest=false;
bool linkController=false;
char controllerFrame[22];
unsigned controllerLength=0;
uint32_t linkStart=0;
uint16_t linkStep=0;
MatrixPanel_I2S_DMA* panel = nullptr;
Renderer* renderer = nullptr;
char lineBuffer[100];
size_t lineLength = 0;
bool lineOverflow = false;
bool demoRunning = false, testRunning = false;
uint8_t demoStep = 0, testStep = 0;
uint32_t sequenceAt = 0, lastFlipAt = 0;
uint8_t brightness = 16;

void help() {
  Serial.println(F("DragTreePanel: 115200 baud, newline"));
  Serial.println(F("STATUS | RESET | LANE n CLEAR | LANE n PRESTAGE ON/OFF | LANE n STAGE ON/OFF"));
  Serial.println(F("LINK TEST | LINK RX | LINK MC (remembered; LINK DUE alias) | STOP or RESET restores standalone startup"));
  Serial.println(F("LANE n AMBER 1/2/3 | LANE n GO/FOUL/WIN | LANE n RT/ET/IDLE text"));
  Serial.println(F("MODE NUMBERS/TEXT/TIMING/ANIMATIONS ON/OFF | BRIGHTNESS 0..255 | DEMO | TEST | STOP"));
  Serial.println(F("RT/ET/IDLE text: up to 4 supported characters; '-' clears. CLEAR or RESET releases a foul."));
}

void cancelSequence() { demoRunning = testRunning = false; }

void startControllerLink() {
  cancelSequence();
  tree.reset();
  receiver=TreeLink{};
  linkMode=linkController=true;
  linkTest=false;
  controllerLength=0;
  Serial1.begin(250000,SERIAL_8N1,46,-1);
}

// Store only the input selection, never a session, sync state or lights.
void rememberControllerLink(bool enabled) {
  Preferences prefs;
  if (!prefs.begin("drag-tree",false) || prefs.putBool("due",enabled)!=1)
    Serial.println(F("WARNING startup mode not saved"));
  prefs.end();
}

void restoreControllerLink() {
  Preferences prefs;
  if (!prefs.begin("drag-tree",false)) {
    Serial.println(F("WARNING startup mode unavailable; using standalone"));
    return;
  }
  const bool enabled=prefs.getBool("due",false);
  prefs.end();
  if (enabled) startControllerLink();
}

void reportStatus() {
  char message[96];
  if (renderer) {
    snprintf(message, sizeof(message), "STATUS display=READY panels=%u refresh_hz=%d",
             PanelCount, static_cast<int>(panel->calculated_refresh_rate));
  } else {
    snprintf(message, sizeof(message), "STATUS display=INIT_FAILED panels=%u refresh_hz=NA", PanelCount);
  }
  Serial.println(message);
  snprintf(message,sizeof(message),"DragTreePanel firmware=%s protocol=1",PanelFirmwareVersion);
  Serial.println(message);
  if (linkController) Serial.println(F("MODE LINK MC"));
  if (linkMode) Serial.println(receiver.synced() ? F("LINK SYNCED") : F("LINK UNSYNCED"));
}

bool onOff(const char* value, bool& result) {
  if (!strcmp(value,"ON")) { result=true; return true; }
  if (!strcmp(value,"OFF")) { result=false; return true; }
  return false;
}
bool validText(const char* value) {
  if (!value[0] || strlen(value)>4) return false;
  for (const char* p=value; *p; ++p)
    if (!(strchr("0123456789ADEFGILNOPRSTUW.-: ", *p))) return false;
  return true;
}
void command(char* line) {
  if (linkMode) {
    if (!strcmp(line,"RESET") || !strcmp(line,"STOP")) {
      if (linkController) {
        Serial1.end();
        rememberControllerLink(false);
      }
      receiver.stop(); linkMode=linkTest=linkController=false; tree.reset(); tree.laneNumbers=false;
      Serial.println(F("OK link stopped"));
    } else if (!strcmp(line,"STATUS")) reportStatus();
    else if (!strcmp(line,"HELP")) help();
    else if (!linkTest && !linkController) receiver.receive(line,millis());
    return;
  }
  for (char* p=line; *p; ++p) *p=static_cast<char>(toupper(static_cast<unsigned char>(*p)));
  char* tokens[6] = {}; int count=0; char* save=nullptr;
  for (char* t=strtok_r(line," \t",&save); t; t=strtok_r(nullptr," \t",&save)) {
    if (count == 6) { Serial.println(F("ERROR too many fields")); return; }
    tokens[count++]=t;
  }
  if (!count) return;
  if (count==1 && !strcmp(tokens[0],"HELP")) { help(); return; }
  if (count==1 && !strcmp(tokens[0],"STATUS")) { reportStatus(); return; }
  if (!renderer) { Serial.println(F("ERROR display initialization failed; STATUS for details")); return; }
  if (count==2 && !strcmp(tokens[0],"LINK") &&
      (!strcmp(tokens[1],"TEST") || !strcmp(tokens[1],"RX") || !strcmp(tokens[1],"DUE") || !strcmp(tokens[1],"MC"))) {
    if (tree.foulLatched()) { Serial.println(F("ERROR reset foul first")); return; }
    if (!strcmp(tokens[1],"DUE") || !strcmp(tokens[1],"MC")) {
      startControllerLink();
      rememberControllerLink(true);
    } else {
      cancelSequence(); tree.reset(); receiver=TreeLink{};
      linkMode=true; linkTest=!strcmp(tokens[1],"TEST"); linkStart=millis(); linkStep=0;
    }
    Serial.println(F("OK link; STOP to exit")); return;
  }
  if (count==1 && !strcmp(tokens[0],"STOP")) { cancelSequence(); tree.dirty=true; Serial.println(F("OK stopped; lane states retained")); return; }
  if (count==1 && !strcmp(tokens[0],"RESET")) { cancelSequence(); tree.reset(); Serial.println(F("OK reset")); return; }
  if (count==1 && (!strcmp(tokens[0],"DEMO") || !strcmp(tokens[0],"TEST"))) {
    if (tree.foulLatched()) { Serial.println(F("ERROR reset foul before DEMO or TEST")); return; }
    cancelSequence(); tree.reset(); demoRunning=!strcmp(tokens[0],"DEMO"); testRunning=!demoRunning;
    demoStep=0; testStep=0; sequenceAt=millis(); tree.dirty=true;
    Serial.println(demoRunning ? F("OK demo") : F("OK test")); return;
  }
  if (count==2 && !strcmp(tokens[0],"BRIGHTNESS")) {
    char* end=nullptr; long n=strtol(tokens[1],&end,10);
    if (!tokens[1][0] || *end || n<0 || n>255) { Serial.println(F("ERROR brightness 0..255")); return; }
    brightness=static_cast<uint8_t>(n); if(panel) panel->setBrightness8(brightness); tree.dirty=true;
    Serial.println(F("OK brightness; use adequate panel power")); return;
  }
  if (count==3 && !strcmp(tokens[0],"MODE")) {
    bool value; if (!onOff(tokens[2],value)) { Serial.println(F("ERROR expected ON/OFF")); return; }
    if (!strcmp(tokens[1],"NUMBERS")) tree.laneNumbers=value;
    else if (!strcmp(tokens[1],"TEXT")) tree.outcomeText=value;
    else if (!strcmp(tokens[1],"TIMING")) tree.timing=value;
    else if (!strcmp(tokens[1],"ANIMATIONS") || !strcmp(tokens[1],"DRIPS")) tree.animations=value;
    else { Serial.println(F("ERROR unknown mode")); return; }
    tree.dirty=true; Serial.println(F("OK mode")); return;
  }
  if (count>=3 && !strcmp(tokens[0],"LANE") && strlen(tokens[1]) == 1 && tokens[1][0] >= '1' && tokens[1][0] < '1' + LaneCount) {
    const unsigned n=tokens[1][0]-'1'; Lane& lane=tree.lane[n];
    if (count==3 && !strcmp(tokens[2],"CLEAR")) { cancelSequence(); tree.clear(n); Serial.println(F("OK lane cleared")); return; }
    if (lane.signal == Signal::Foul) { Serial.println(F("ERROR foul latched: LANE n CLEAR or RESET")); return; }
    bool value;
    if (count==4 && (!strcmp(tokens[2],"PRESTAGE") || !strcmp(tokens[2],"STAGE")) && onOff(tokens[3],value)) {
      cancelSequence(); if (!strcmp(tokens[2],"PRESTAGE")) lane.pre=value; else lane.stage=value;
    } else if (count==4 && !strcmp(tokens[2],"AMBER") && strlen(tokens[3])==1 && tokens[3][0]>='1' && tokens[3][0]<='3') {
      cancelSequence(); tree.setSignal(n,static_cast<Signal>(static_cast<int>(Signal::Amber1)+tokens[3][0]-'1'));
    } else if (count==3 && (!strcmp(tokens[2],"GO") || !strcmp(tokens[2],"FOUL"))) {
      cancelSequence(); tree.setSignal(n,!strcmp(tokens[2],"GO") ? Signal::Go : Signal::Foul, millis());
    } else if (count==3 && !strcmp(tokens[2],"WIN")) {
      cancelSequence();
      for (auto& other : tree.lane) other.win=false;
      lane.win=true;
    } else if (count==4 && (!strcmp(tokens[2],"RT") || !strcmp(tokens[2],"ET") || !strcmp(tokens[2],"IDLE")) && validText(tokens[3])) {
      cancelSequence(); char* target=!strcmp(tokens[2],"RT") ? lane.rt : !strcmp(tokens[2],"ET") ? lane.et : lane.idle;
      if (!strcmp(tokens[3],"-")) target[0]='\0'; else { strncpy(target,tokens[3],4); target[4]='\0'; }
    } else { Serial.println(F("ERROR invalid lane command")); return; }
    tree.dirty=true; Serial.println(F("OK lane")); return;
  }
  Serial.println(F("ERROR unknown command; HELP"));
}

void readSerial() {
  for (unsigned budget=128; budget && Serial.available(); --budget) {
    const char c=static_cast<char>(Serial.read());
    if (c=='\r' && !linkMode) continue;
    if (c=='\n') {
      if (linkMode && lineLength && lineBuffer[lineLength-1]=='\r') --lineLength;
      if (lineOverflow) { if (!linkMode) Serial.println(F("ERROR invalid command")); }
      else { lineBuffer[lineLength]='\0'; command(lineBuffer); }
      lineLength=0; lineOverflow=false;
    } else if (!lineOverflow) {
      if (!c || lineLength+1>=sizeof(lineBuffer)) lineOverflow=true;
      else lineBuffer[lineLength++]=c;
    }
  }
}

void readController() {
  for (unsigned budget=128; budget && Serial1.available(); --budget) {
    const int c=Serial1.read();
    if (c=='!') controllerLength=0;
    if (c=='\n') {
      if (controllerLength==21) {
        controllerFrame[21]='\0';
        receiver.receive(controllerFrame,millis());
      }
      controllerLength=0;
    } else if (controllerLength<sizeof(controllerFrame)) {
      controllerFrame[controllerLength++]=static_cast<char>(c);
    }
  }
}

// Simulated transmitter only. Never advance a received race on a local clock.
void advanceLinkTest(uint32_t now) {
  const uint32_t age=now-linkStart;
  if (!linkTest || age>=5000 || age/50<linkStep) return;
  const uint8_t left[]  = {0,1,3,7,11,19,32,32,32,32};
  const uint8_t right[] = {0,0,1,3,3,3,31,64,64,64};
  const unsigned step=age/500;
  char frame[22];
  snprintf(frame,sizeof(frame),"!1%c0001%04X%02X0000%02X",linkStep ? 'D':'S',
           unsigned(linkStep),unsigned(left[step]),unsigned(right[step]));
  snprintf(frame+19,3,"%02X",unsigned(linkCrc(frame,19)));
  receiver.receive(frame,now);
  linkStep=age/50+1;
}

void advanceSequence(uint32_t now) {
  if (testRunning && now-sequenceAt>=3000) {
    sequenceAt=now; if (++testStep>=5) { testRunning=false; testStep=0; }
    tree.dirty=true;
  }
  if (!demoRunning || now-sequenceAt<700) return;
  sequenceAt=now;
  switch (demoStep++) {
    case 0: tree.lane[0].pre=tree.lane[1].pre=true; break;
    case 1: tree.lane[0].stage=tree.lane[1].stage=true; break;
    case 2: tree.setSignal(0,Signal::Amber1); tree.setSignal(1,Signal::Amber1); break;
    case 3: tree.setSignal(0,Signal::Amber2); tree.setSignal(1,Signal::Foul, now); break;
    case 4: tree.setSignal(0,Signal::Amber3); break;
    case 5: tree.setSignal(0,Signal::Go); tree.lane[0].win=true; demoRunning=false; break;
  }
  tree.dirty=true;
}

void setup() {
  Serial.begin(115200);
  HUB75_I2S_CFG config=panelConfig();
  panel=new MatrixPanel_I2S_DMA(config);
  if (!panel || !panel->begin()) { Serial.println(F("ERROR panel DMA initialization failed")); return; }
  panel->setBrightness8(brightness);
  renderer=new Renderer(*panel);
  restoreControllerLink();
  Serial.println(F("DragTreePanel ready; display starts blank. HELP for commands."));
  reportStatus();
}
void loop() {
  readSerial();
  if (linkController) readController();
  const uint32_t now=millis();
  if (linkMode) {
    receiver.tick(now);
    advanceLinkTest(now);
  } else advanceSequence(now);
  if (!linkMode && !testRunning) {
    for (const auto& lane : tree.lane) {
      if ((tree.animations && lane.signal == Signal::Foul && now - lane.foulAtMs >= 500 &&
           !lane.foulStampDisplayed) ||
          (tree.animations && lane.signal == Signal::Go && lane.win && now - lastFlipAt >= 250)) {
        tree.dirty = true;
        break;
      }
    }
  }
  // Leave time for at least one scan frame after a buffer flip.
  const uint32_t frameWait = panel && panel->calculated_refresh_rate > 0
      ? 1000UL / static_cast<uint32_t>(panel->calculated_refresh_rate) + 1 : 50;
  State& visible = linkMode ? receiver.display : tree;
  if (renderer && visible.dirty && now-lastFlipAt>=frameWait) {
    renderer->draw(visible,testRunning ? testStep : -1,now);
    panel->flipDMABuffer(); lastFlipAt=now; visible.dirty=false;
    if (!linkMode && !testRunning && tree.animations)
      for (auto& lane : tree.lane)
        if (lane.signal == Signal::Foul && now-lane.foulAtMs >= 500) lane.foulStampDisplayed=true;
  }
}
