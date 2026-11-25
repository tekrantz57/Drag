#include <cassert>
#include <cstring>
#include <iostream>
#include "../../DragTreePanelTest/DragTreePanelTest.ino"

void send(const char* text) { char copy[100]; strcpy(copy,text); command(copy); }
uint16_t pixelAt(int x, int y) {
  int px, py; physical(x,y,px,py);
  return panel->pixels[py][px];
}
int main() {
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
  send("LANE 1 FOUL"); send("LANE 1 GO");
  assert(tree.lane[0].signal==Signal::Foul);
  send("TEST"); assert(!testRunning && tree.lane[0].signal==Signal::Foul);
  send("DEMO"); assert(!demoRunning && tree.lane[0].signal==Signal::Foul);
  send("LANE 1 CLEAR"); assert(tree.lane[0].signal==Signal::Idle && tree.lane[1].signal==Signal::Amber2);
  send("RESET"); send("DEMO");
  for (int i=1;i<=6;++i) advanceSequence(i*700);
  assert(tree.lane[0].signal==Signal::Go && tree.lane[1].signal==Signal::Foul && !demoRunning);
  send("STOP"); assert(tree.lane[1].signal==Signal::Foul);
  send("RESET"); send("LANE 1 RT 9.99"); send("MODE TIMING ON");
  assert(!strcmp(tree.lane[0].rt,"9.99") && tree.timing);
  send("LANE 1 RT 12345"); assert(!strcmp(tree.lane[0].rt,"9.99"));
  send("BRIGHTNESS 32"); assert(brightness==32); send("BRIGHTNESS -1"); assert(brightness==32);
  send("RESET"); send("LANE 1 GO"); renderer->draw(tree);
  const auto green=panel->color565(0,255,0);
  int px,py; physical(0,0,px,py); assert(panel->pixels[py][px]==green);
  physical(16,0,px,py); assert(panel->pixels[py][px]==0);
  if (PanelCount == 2) {
    send("LANE 3 FOUL"); send("LANE 4 GO"); renderer->draw(tree);
    physical(32,0,px,py); assert(panel->pixels[py][px]==panel->color565(255,0,0));
    physical(48,0,px,py); assert(panel->pixels[py][px]==green);
    send("LANE 3 GO"); assert(tree.lane[2].signal==Signal::Foul && tree.foulLatched());
    send("RESET"); assert(!tree.foulLatched());
  } else { send("LANE 3 GO"); assert(tree.lane[0].signal==Signal::Go); }
  send("RESET"); send("LANE 1 GO"); send("LANE 1 WIN"); renderer->draw(tree);
  assert(pixelAt(2,43)==0);
  send("LANE 1 FOUL"); renderer->draw(tree);
  const auto red=panel->color565(255,0,0);
  for (int y=43; y<48; ++y) for (int x=0; x<16; ++x) assert(pixelAt(x,y)==red);
  assert(pixelAt(1,29)==0); // FOUL text still renders.
  delete renderer;
  delete panel;
  std::cout << "Tree panel state, commands, latch, and mapping tests passed.\n";
}
