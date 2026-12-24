#include <cassert>
#include <cstring>
#include <iostream>
#include "../../DragTreePanel/DragTreePanel.ino"
#include "../../dragMC/PanelMirror.h"

void send(const char* text) { char copy[100]; strcpy(copy,text); command(copy); }
uint16_t pixelAt(int x, int y) {
  int px, py; physical(x,y,px,py);
  return panel->pixels[py][px];
}
int main() {
  assert(panelConfig().getPixelColorDepthBits() == 4);
  assert(panelConfig().i2sspeed == HUB75_I2S_CFG::HZ_16M);
  MatrixPanel_I2S_DMA::beginSucceeds = false;
  setup();
  assert(!renderer);
  send("STATUS");
  assert(Serial.output.find("STATUS display=INIT_FAILED panels=" + std::to_string(PanelCount) + " refresh_hz=NA") != std::string::npos);
  Serial.output.clear();
  send("HELP"); send("TEST"); send("DEMO"); send("LANE 1 GO");
  assert(Serial.output.find("STATUS | RESET") != std::string::npos);
  assert(Serial.output.find("ERROR display initialization failed") != std::string::npos);
  assert(Serial.output.find("OK") == std::string::npos);
  assert(!testRunning && !demoRunning && tree.lane[0].signal == Signal::Idle);
  delete panel;
  MatrixPanel_I2S_DMA::beginSucceeds = true;
  setup();
  Serial.output.clear();
  send("STATUS");
  assert(Serial.output.find("STATUS display=READY panels=" + std::to_string(PanelCount) + " refresh_hz=60") != std::string::npos);
  assert(panelConfig().chain_length == PanelCount);
  assert(tree.lane[0].signal == Signal::Idle && tree.lane[1].signal == Signal::Idle);
  for(int x=0;x<static_cast<int>(32*PanelCount);++x) for(int y=0;y<64;++y) { int px,py; physical(x,y,px,py); assert(px>=0 && px<static_cast<int>(64*PanelCount) && py>=0 && py<32); assert(px/64==x/32 && py==x%32); }
  send("LANE 1 PRESTAGE ON"); send("LANE 2 AMBER 2");
  assert(tree.lane[0].pre && tree.lane[1].signal==Signal::Amber2);
  send("LANE 1 STAGE ON"); renderer->draw(tree);
  const auto white=panel->color565(255,255,255);
  const auto amber=panel->color565(255,100,0);
  assert(pixelAt(8,9)==white && pixelAt(8,14)==white);
  assert(pixelAt(6,7)==0 && pixelAt(6,12)==0);
  assert(pixelAt(24,24)==0 && pixelAt(24,39)==amber && pixelAt(24,54)==0);
  for (int step=1;step<=3;++step) {
    const std::string cmd="LANE 1 AMBER "+std::to_string(step);
    send(cmd.c_str()); renderer->draw(tree);
    for (int light=0;light<3;++light)
      assert(pixelAt(8,24+light*15)==(light==step-1 ? amber : 0));
    assert(pixelAt(24,24)==0 && pixelAt(24,39)==amber && pixelAt(24,54)==0);
  }
  send("LANE 1 FOUL"); send("LANE 1 GO");
  assert(tree.lane[0].signal==Signal::Foul);
  send("TEST"); assert(!testRunning && tree.lane[0].signal==Signal::Foul);
  send("DEMO"); assert(!demoRunning && tree.lane[0].signal==Signal::Foul);
  send("LANE 1 CLEAR"); assert(tree.lane[0].signal==Signal::Idle && tree.lane[1].signal==Signal::Amber2);
  send("RESET"); send("DEMO");
  for (int i=1;i<=6;++i) {
    advanceSequence(i*700);
    renderer->draw(tree);
    if (i>=3 && i<=5)
      for (int light=0;light<3;++light)
        assert(pixelAt(8,24+light*15)==(light==i-3 ? amber : 0));
  }
  assert(tree.lane[0].signal==Signal::Go && tree.lane[1].signal==Signal::Foul && !demoRunning);
  assert(tree.lane[0].win && !tree.lane[1].win);
  renderer->draw(tree,-1,4200);
  assert(pixelAt(2,3)==panel->color565(255,255,255));
  send("STOP"); assert(tree.lane[1].signal==Signal::Foul);
  send("RESET"); send("LANE 1 RT 9.99"); send("MODE TIMING ON");
  assert(!strcmp(tree.lane[0].rt,"9.99") && tree.timing);
  send("LANE 1 RT 12345"); assert(!strcmp(tree.lane[0].rt,"9.99"));
  send("BRIGHTNESS 32"); assert(brightness==32); send("BRIGHTNESS -1"); assert(brightness==32);
  send("RESET"); send("LANE 1 GO"); renderer->draw(tree);
  const auto green=panel->color565(0,255,0);
  assert(pixelAt(7,21)==0 && pixelAt(4,21)==green && pixelAt(11,21)==green);
  int px,py; physical(0,0,px,py); assert(panel->pixels[py][px]==green);
  physical(16,0,px,py); assert(panel->pixels[py][px]==0);
  if (PanelCount == 2) {
    send("LANE 3 FOUL"); send("LANE 4 GO"); renderer->draw(tree);
    physical(32,0,px,py); assert(panel->pixels[py][px]==panel->color565(255,0,0));
    physical(48,0,px,py); assert(panel->pixels[py][px]==green);
    send("LANE 3 GO"); assert(tree.lane[2].signal==Signal::Foul && tree.foulLatched());
    send("RESET"); assert(!tree.foulLatched());
  } else { send("LANE 3 GO"); assert(tree.lane[0].signal==Signal::Go); }
  send("RESET"); send("MODE TEXT OFF"); send("LANE 1 GO"); send("LANE 1 WIN"); renderer->draw(tree);
  assert(pixelAt(2,43)==0);
  renderer->draw(tree,-1,0);
  const auto flagPixel=pixelAt(2,3);
  assert(flagPixel==white);
  renderer->draw(tree,-1,500);
  assert(pixelAt(2,3)==green);
  send("MODE ANIMATIONS OFF"); renderer->draw(tree,-1,500);
  assert(pixelAt(2,3)==white);
  send("MODE ANIMATIONS ON");
  send("MODE TEXT ON"); send("LANE 1 FOUL"); renderer->draw(tree);
  const auto red=panel->color565(255,0,0);
  assert(pixelAt(5,17)==0 && pixelAt(5,53)==0);
  assert(pixelAt(4,17)==red && pixelAt(11,17)==red);
  send("RESET"); testMillis=10000;
  send("LANE 1 FOUL");
  renderer->draw(tree,-1,10499);
  assert(pixelAt(1,0)==red && pixelAt(12,0)==red);
  renderer->draw(tree,-1,11000);
  const auto purple=panel->color565(96,0,128);
  assert(pixelAt(2,3)==purple && pixelAt(12,3)==purple);
  assert(pixelAt(1,20)==red);
  assert(pixelAt(5,17)==0 && tree.lane[0].signal==Signal::Foul);
  send("MODE ANIMATIONS OFF"); renderer->draw(tree,-1,12000);
  assert(pixelAt(2,3)==red && tree.lane[0].signal==Signal::Foul);
  send("MODE ANIMATIONS ON"); testMillis=10500; send("LANE 2 FOUL");
  renderer->draw(tree,-1,10600);
  assert(pixelAt(2,3)==purple && pixelAt(28,3)==red);
  send("LANE 1 CLEAR");
  assert(tree.lane[0].signal==Signal::Idle && tree.lane[1].signal==Signal::Foul);
  if (PanelCount == 2) {
    send("RESET");
    send("LANE 1 GO"); send("LANE 2 GO"); send("LANE 3 GO"); send("LANE 4 GO");
    send("LANE 1 WIN"); send("LANE 3 WIN");
    renderer->draw(tree,-1,0);
    assert(!tree.lane[0].win && tree.lane[2].win);
    assert(pixelAt(2,3)==green && pixelAt(34,3)==white && pixelAt(50,3)==green);
    send("LANE 1 FOUL"); send("LANE 2 FOUL"); send("LANE 3 FOUL"); send("LANE 4 FOUL");
    renderer->draw(tree,-1,testMillis);
    for (int lane=0;lane<4;++lane)
      assert(tree.lane[lane].signal==Signal::Foul && pixelAt(lane*16+2,3)==red);
  }
  TreeLink link;
  const char* syncFrame="!1S000100000000000028";
  const char* goFrame="!1D000100012000001CF6";
  assert(!link.receive(goFrame,0));
  assert(link.receive(syncFrame,0));
  assert(!link.receive("!1D000100012000001CF7",1));
  assert(!link.receive("!1D0001",1));
  assert(link.receive(goFrame,2));
  renderer->draw(link.display);
  assert(pixelAt(8,24)==green);
  for (int y : {24,39,54}) assert(pixelAt(16*(LaneCount-1)+8,y)==amber);
  assert(!link.receive("!1D00010002040000601B",3));
  assert(link.display.lane[0].signal==Signal::Go);
  assert(link.receive("!1D000100024000002076",4));
  assert(!link.receive("!1D000100032000002065",5));
  assert(link.display.foulLatched());
  assert(!link.receive(goFrame,153));
  link.tick(154);
  assert(!link.synced() && !link.display.foulLatched());
  assert(!link.receive(syncFrame,155) && !link.receive(goFrame,156));
  assert(link.receive("!1S000200000000000093",157));
  assert(link.receive("!1X000200010000000088",158) && !link.synced());
  TreeLink rollover;
  assert(rollover.receive(syncFrame,UINT32_MAX-99));
  assert(rollover.receive("!1D000100010008100094",UINT32_MAX-99)==(PanelCount==2));
  if (PanelCount==2) assert(rollover.display.lane[2].signal==Signal::Amber3);
  rollover.tick(49); assert(rollover.synced());
  rollover.tick(50); assert(!rollover.synced());

  testMillis=20000;
  send("RESET"); send("LINK TEST");
  for (unsigned i=0;i<100;++i) {
    testMillis=20000+i*50;
    loop();
    if (i==60) assert(pixelAt(8,24)==green && pixelAt(16*(LaneCount-1)+8,39)==amber);
  }
  send("DEMO");
  assert(!demoRunning && receiver.synced() && pixelAt(16*(LaneCount-1)+8,24)==red);
  testMillis+=150; loop();
  assert(!receiver.synced() && !pixelAt(8,24) && !pixelAt(16*(LaneCount-1)+8,24));
  send("STOP"); assert(!linkMode);
  Serial.input="LINK RX\r\n"+std::string(140,'!')+"\n"+syncFrame+"\r\n"+goFrame+"\n";
  testMillis+=50; loop();
  assert(linkMode && !receiver.synced());
  testMillis+=50; loop();
  assert(receiver.synced() && pixelAt(8,24)==green);
  Serial.input="RESET\r\n";
  testMillis+=50; loop();
  assert(!linkMode && !pixelAt(8,24));
  send("LINK MC");
  send("STATUS");
  assert(Serial.output.find("DragTreePanel firmware=0.1.0 protocol=1")!=std::string::npos);
  PanelMirror mirror;
  uint8_t lamps[4]={127,0,0,64};
  auto pump=[&]() {
    testMillis+=25;
    mirror.service(Serial1,testMillis,lamps);
    loop();
  };
  mirror.start(PanelMirror::Lamps);
  Serial1.space=21; pump(); assert(!receiver.synced());
  Serial1.space=127; Serial1.input="!1broken"; pump(); pump();
  const int right=16*(LaneCount-1)+8;
  assert(receiver.synced() && pixelAt(right,59)==red);
  for (int y=5; y<=59; y+=9) assert(pixelAt(8,y)!=0);
  lamps[3]=32; pump();
  assert(!pixelAt(right,59) && pixelAt(right,50)==green);
  mirror.start(PanelMirror::Off); pump();
  assert(!receiver.synced() && !pixelAt(right,50));
  lamps[0]=4; lamps[3]=3;
  mirror.start(PanelMirror::Race); pump(); pump();
  assert(pixelAt(8,24)==amber && pixelAt(right,14)==white);
  lamps[0]=32; lamps[3]=16; pump();
  assert(pixelAt(8,24)==green && pixelAt(right,54)==amber);
  for (int i=0;i<10;++i) pump();
  assert(receiver.synced());
  testMillis+=150; loop();
  assert(!receiver.synced() && !pixelAt(8,24));
  pump(); assert(!receiver.synced());
  mirror.start(PanelMirror::Race); pump(); pump();
  assert(receiver.synced() && pixelAt(8,24)==green);
  assert(Preferences::due && Preferences::writes==1);
  auto reboot=[]() {
    delete renderer; renderer=nullptr;
    delete panel; panel=nullptr;
    Serial1.end();
    linkController=linkMode=linkTest=false;
    tree=State{};
    receiver=TreeLink{};
    setup();
    testMillis+=25; loop();
  };
  reboot();
  assert(linkController && linkMode && !receiver.synced() && !pixelAt(8,24));
  pump(); pump();
  assert(!receiver.synced() && !pixelAt(8,24) && Preferences::writes==1);
  mirror.start(PanelMirror::Race); pump(); pump();
  assert(receiver.synced() && pixelAt(8,24)==green);
  send("STOP");
  reboot();
  assert(!linkMode && !Preferences::due && Preferences::writes==2);
  send("DEMO"); assert(demoRunning);
  send("RESET");
  Preferences::writable=false;
  send("LINK DUE");
  assert(linkController && Serial.output.find("WARNING startup mode not saved")!=std::string::npos);
  Preferences::writable=true;
  send("RESET");
  assert(!linkController && !Preferences::due);
  delete renderer;
  delete panel;
  std::cout << "Tree panel state, commands, latch, and mapping tests passed.\n";
}
