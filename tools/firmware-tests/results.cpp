#include <cassert>
#include <iostream>
#include "../../dragMC/dragMC.ino"

void resetTest(RaceMode mode) {
  Serial.output.clear();
  Serial.input.clear();
  Serial.inputPosition = 0;
  Serial.writeQuota = 1;
  testTimeMs = 0;
  testSubmillisUs = 0;
  testReadCostUs = 0;
  maximumScanGapUs = maximumScanDurationUs = 0;
  scanTimingAvailable = false;
  serialQueueCount = serialQueueHead = serialQueueTail = serialHeadOffset = 0;
  droppedSerialMessageCount = 0;
  raceMode = mode;
  starterButtonMode = startAuthorized = false;
  raceSetupHeld = false;
  lightTestEnabled = false;
  stagedDelayMs = DEFAULT_STAGED_DELAY_MS;
  activeLaneCount = 4;
  leftLane = 0;
  rightLane = 3;
  heatLaneMask = splitLaneMask = 0x0F;
  sensorMonitorEnabled = false;
  sensorMonitorLaneMask = 0x0F;
  raceArmed = true;
  enterState(TreeState::WaitingForAllLanes, 0);
  serialQueueCount = serialQueueHead = serialQueueTail = 0;
}

size_t count(const std::string& text, const std::string& value) {
  size_t matches = 0, at = 0;
  while ((at = text.find(value, at)) != std::string::npos) {
    ++matches;
    at += value.size();
  }
  return matches;
}

void drain() {
  for (int iteration = 0; iteration < 100000; ++iteration) {
    serviceRaceResults();
    serviceSerialOutput();
    assert(serialQueueCount <= SERIAL_QUEUE_CAPACITY);
    if (!raceResultsPending && serialQueueCount == 0) return;
  }
  assert(false && "Result delivery did not finish");
}

void command(const std::string& payload) {
  char frame[128];
  snprintf(frame, sizeof(frame), "%s:%02X", payload.c_str(), calculateChecksum(payload.c_str()));
  processCommand(frame);
  drain();
}

void stage(bool blocked) {
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane) {
    for (uint8_t sensor = 0; sensor < SENSORS_PER_LANE; ++sensor) {
      testPinLevels[SENSOR_PINS[lane][sensor]] =
          blocked && (sensor == PreStageSensor || sensor == StageSensor) ? HIGH : LOW;
      sensors[lane][sensor] = DebouncedBeamSensor{};
      sensors[lane][sensor].begin(SENSOR_PINS[lane][sensor]);
#ifdef DRAG_DUE_CAPTURE
      // Fixture: establish an already-held staging state without manufacturing edges.
      sensors[lane][sensor].setEnabled(true);
      sensors[lane][sensor].update(0, true);
#endif
    }
  }
}

void compactProtocolTests() {
  resetTest(RaceMode::HeadsUp);
  raceArmed = false;
  command("SETUP:BEGIN");
  command("ARM:AUTO");
  assert(!raceSetupHeld && !raceArmed && count(Serial.output, "REQUIRES_PROTOCOL_13") == 2);
  command("SET:LANES:2x");
  command("SET:HEAT_LANES:1,,4");
  assert(activeLaneCount == 4 && heatLaneMask == 15);
  Serial.input = std::string(110, 'Z') + "\nPING:00\nPI\rNG:10\n";
  char ping[16];
  snprintf(ping, sizeof(ping), "PING:%02X\r\n", calculateChecksum("PING"));
  Serial.input += ping;
  while (Serial.available()) updateSerialCommands();
  drain();
  assert(count(Serial.output, "ERROR:COMMAND:TOO_LONG") == 1);
  assert(count(Serial.output, "ERROR:CHECKSUM") == 1);
  assert(count(Serial.output, "ERROR:COMMAND:INVALID_CHARACTERS") == 1);
  assert(count(Serial.output, "ACK:PING") == 1);

  Serial.output.clear();
  trackLengthInX1000 = 10000000;
  speedTrapLengthInX1000 = 9999999;
  stagedDelayMs = 5000;
  stagingToken = UINT16_MAX;
  testTimeMs = UINT32_MAX;
  protocolSequence = UINT32_MAX;
  for (auto& dial : dialMs) dial = 60000;
  sendHello();
  sendHeartbeat(testTimeMs);
  sendStatus();
  assert(serialQueueCount == 14 && !droppedSerialMessageCount);
  assert(queueProtocolMessage("SN:4:INTERVAL_1:IN:1:CAP:1:BLK:1:RAW:1:E:4294967295:US:4294967295"));
  assert(queueProtocolMessage("EV:L4:RT:-2147483648"));
  assert(protocolSequence == 0);
  protocolSequence = UINT32_MAX - 1;
  assert(queueProtocolMessage("EV:TREE:WAITING_FOR_ALL_LANES"));
  assert(!queueProtocolMessage(("EV:" + std::string(60, 'X')).c_str()));
  assert(protocolSequence == UINT32_MAX);
  assert(!queueProtocolMessage(std::string(SERIAL_FRAME_SIZE - 4, 'X').c_str()));
  assert(queueProtocolMessage(std::string(SERIAL_FRAME_SIZE - 5, 'X').c_str()));
  drain();
  assert(count(Serial.output, "ST:TREE:WAITING_FOR_ALL_LANES:HEADS_UP:4:1,2,3,4:10000000:9999999:") == 1);
  assert(count(Serial.output, "HB:4294967295:S:4294967295:STATE:WAITING_FOR_ALL_LANES:TOKEN:65535:") == 1);
  assert(count(Serial.output, "EV:TREE:WAITING_FOR_ALL_LANES:S:4294967295:T:4294967295:") == 1);
  assert(count(Serial.output, "EV:L4:RT:-2147483648:S:0:T:4294967295:") == 1);
  size_t start = 0;
  while (start < Serial.output.size()) {
    const size_t end = Serial.output.find('\n', start);
    assert(end != std::string::npos && end - start <= SERIAL_FRAME_SIZE - 2);
    const auto frame = Serial.output.substr(start, end - start);
    assert(frame.size() > 3 && frame[frame.size() - 3] == ':');
    for (char c : frame) assert(c >= ' ' && c <= '~');
    const auto payload = frame.substr(0, frame.size() - 3);
    assert(calculateChecksum(payload.c_str()) == std::stoul(frame.substr(frame.size() - 2), nullptr, 16));
    start = end + 1;
  }
  trackLengthInX1000 = DEFAULT_TRACK_LENGTH_IN_X1000;
  speedTrapLengthInX1000 = DEFAULT_SPEED_TRAP_LENGTH_IN_X1000;
  for (auto& dial : dialMs) dial = DEFAULT_DIAL_MS;
  stagingToken = 0;
  protocolSequence = 0;
  std::cout << "Compact frame bounds, checksum, version and recovery tests passed.\n";
}

void singleArmTests() {
  resetTest(RaceMode::HeadsUp);
  command("ARM:AUTO:13");
  stage(true);
  updateTree(0);
  assert(treeState == TreeState::StagingHold);
  updateTree(stagedDelayMs);
  assert(treeState == TreeState::RaceActive);
  for (auto& lane : lanes) lane.fouled = true;
  updateTree(stagedDelayMs + 1);
  assert(!raceArmed && treeState == TreeState::ShowingResults);
  drain();
  stage(false);
  updateTree(testTimeMs + RESULT_HOLD_MS);
  updateTree(testTimeMs + RESULT_HOLD_MS + TRACK_CLEAR_HOLD_MS);
  stage(true);
  updateTree(testTimeMs + 10000);
  assert(treeState == TreeState::WaitingForAllLanes && !raceArmed);
  command("ARM:AUTO:13");
  assert(raceArmed);
  command("RESET");
  stage(true);
  updateTree(testTimeMs + 11000);
  assert(!raceArmed && treeState == TreeState::WaitingForAllLanes);
}

void starterTests() {
  for (auto mode : {RaceMode::HeadsUp, RaceMode::Bracket}) {
    for (auto tree : {TreeMode::Full, TreeMode::Pro}) {
      resetTest(mode);
      treeMode = tree;
      heatLaneMask = 1;
      stage(false);
      command("ARM:MANUAL:13");
      command("START_TREE:1");
      assert(!startAuthorized && treeState == TreeState::WaitingForAllLanes);
      stage(true);
      updateTree(0);
      const auto token = stagingToken;
      testTimeMs = 10000;
      updateTree(testTimeMs);
      assert(treeState == TreeState::StagingHold && !startAuthorized);
      command("START_TREE:" + std::to_string(token));
      assert(startAuthorized);
      const auto authorizedAt = stateStartedAtMs;
      testTimeMs += 10;
      command("START_TREE:" + std::to_string(token));
      assert(stateStartedAtMs == authorizedAt);
      updateTree(authorizedAt + stagedDelayMs - 1);
      assert(treeState == TreeState::StagingHold);
      updateTree(authorizedAt + stagedDelayMs);
      assert(treeState == TreeState::RaceActive);

      // A setup or ARM request must not replace an active race.
      starterButtonMode = false;
      const auto epoch = raceEpochUs;
      command("SETUP:BEGIN:13");
      command("ARM:MANUAL:13");
      assert(!raceSetupHeld && !starterButtonMode && treeState == TreeState::RaceActive && raceEpochUs == epoch);
      assert(Serial.output.find("ERROR:STATE:SETUP") != std::string::npos);
      assert(Serial.output.find("ERROR:STATE:ARM") != std::string::npos);
      command("RESET");
      command("SETUP:BEGIN:13");
      assert(raceSetupHeld);
      command("SETUP:CANCEL");
      assert(raceSetupHeld && Serial.output.find("ACK:SETUP:CANCEL") != std::string::npos);
      updateTree(testTimeMs);
      assert(treeState == TreeState::WaitingForAllLanes);
      command("ARM:MANUAL:13");
      assert(!raceSetupHeld);
      assert(starterButtonMode && treeState == TreeState::WaitingForAllLanes && !startAuthorized);
#ifdef DRAG_DUE_CAPTURE
      testTimeMs += 3;  // Re-arming takes a fresh baseline and requalifies held stage beams.
      scanSensors(testTimeMs);
#endif
      updateTree(testTimeMs);
      command("START_TREE:" + std::to_string(stagingToken));
      assert(startAuthorized);
      stage(false);
      updateTree(testTimeMs);
      assert(treeState == TreeState::WaitingForAllLanes && !startAuthorized);
      stage(true);
      updateTree(testTimeMs);
      const auto restagedToken = stagingToken;
      assert(restagedToken != token);
      command("START_TREE:" + std::to_string(token));
      assert(!startAuthorized);
      lightTestEnabled = true;
      command("START_TREE:" + std::to_string(restagedToken));
      assert(!startAuthorized);
      lightTestEnabled = false;
      stagedDelayMs = 0;
      command("START_TREE:" + std::to_string(restagedToken));
      updateTree(testTimeMs);
      assert(treeState == TreeState::RaceActive);

      command("RESET");
      command("ARM:AUTO:13");
      assert(!starterButtonMode);
#ifdef DRAG_DUE_CAPTURE
      testTimeMs += 3;
      scanSensors(testTimeMs);
#endif
      updateTree(testTimeMs);
      updateTree(testTimeMs);
      assert(treeState == TreeState::RaceActive);
      command("START_TREE:" + std::to_string(stagingToken));
      assert(!startAuthorized);
    }
  }
  std::cout << "Firmware starter-button tests passed.\n";
}

void shortPulseTests() {
  resetTest(RaceMode::HeadsUp);
  stage(true);
  heatLaneMask = 1;
  treeMode = TreeMode::Full;
  treeState = TreeState::RaceActive;
  raceEpochUs = 0;
  testTimeMs = 1601;
  testPinLevels[A1] = LOW;
  scanSensors(testTimeMs);
  updateLaneRace(0);
  testTimeMs = 1602;
  testPinLevels[A3] = HIGH;
  scanSensors(testTimeMs);
  updateLaneRace(0);
  assert(!lanes[0].finished && lanes[0].pendingDownstreamMask);
  testPinLevels[A3] = LOW;
  testTimeMs = 1604;
  scanSensors(testTimeMs);
  updateLaneRace(0);
  assert(lanes[0].launched && lanes[0].finished && lanes[0].elapsedUs == 1000);

  for (auto mode : {RaceMode::HeadsUp, RaceMode::Bracket}) {
    resetTest(mode);
    stage(false);
    heatLaneMask = 1;
    splitLaneMask = 0;
    treeState = TreeState::RaceActive;
    testPinLevels[A3] = HIGH;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(!lanes[0].finished);
    testPinLevels[A3] = LOW;
    scanSensors(testTimeMs);
    lanes[0].launched = true;
    lanes[0].launchedAtUs = 1000;
    testTimeMs = 20;
    testSubmillisUs = 100;
    testPinLevels[A2] = HIGH;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(lanes[0].crossedSpeedTrap && lanes[0].speedTrapAtUs == 20100);
    testSubmillisUs = 500;
    testPinLevels[A2] = LOW;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(sensors[0][SpeedTrapSensor].lastRawPulseWidthUs() == 400);
    testSubmillisUs = 600;
    testPinLevels[A2] = HIGH;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(lanes[0].speedTrapAtUs == 20100);
    testTimeMs = 30;
    testSubmillisUs = 0;
    testPinLevels[A3] = HIGH;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(lanes[0].finished && lanes[0].elapsedUs == 29000);
    testSubmillisUs = 300;
    testPinLevels[A3] = LOW;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(sensors[0][FinishSensor].lastRawPulseWidthUs() == 300);
    testSubmillisUs = 500;
    testPinLevels[A3] = HIGH;
    scanSensors(testTimeMs);
    updateLaneRace(0);
    assert(lanes[0].finishedAtUs == 30000 && lanes[0].elapsedUs == 29000);
    assert(sensors[0][FinishSensor].blockedEdgeCount() == 3);

    // Both interval inputs must catch the same short pulse staging rejects.
    splitLaneMask = 1;
    testTimeMs = 40;
    testSubmillisUs = 0;
    testPinLevels[A0] = testPinLevels[A1] = testPinLevels[2] = testPinLevels[3] = HIGH;
    scanSensors(testTimeMs);
    assert(!sensors[0][PreStageSensor].isBlocked() && !sensors[0][StageSensor].isBlocked());
    assert(sensors[0][Split1Sensor].becameBlocked() && sensors[0][Split2Sensor].becameBlocked());
    testSubmillisUs = 500;
    testPinLevels[A0] = testPinLevels[A1] = testPinLevels[2] = testPinLevels[3] = LOW;
    scanSensors(testTimeMs);
    assert(!sensors[0][StageSensor].becameBlocked());
    assert(sensors[0][Split1Sensor].becameUnblocked() && sensors[0][Split2Sensor].becameUnblocked());
    testTimeMs = 41;
    testSubmillisUs = 0;
    testPinLevels[A0] = testPinLevels[A1] = HIGH;
    scanSensors(testTimeMs);
    testTimeMs = 43;
    scanSensors(testTimeMs);
    assert(sensors[0][PreStageSensor].isBlocked() && sensors[0][StageSensor].isBlocked());
  }

  resetSensorDiagnostics();
  recordScanStart(ULONG_MAX - 15UL);
  recordScanStart(20);
  assert(maximumScanGapUs == 36);
  recordScanStart(100);
  assert(maximumScanGapUs == 80);
  resetSensorDiagnostics();
  assert(!scanTimingAvailable && maximumScanGapUs == 0 && maximumScanDurationUs == 0);
  testReadCostUs = 4;
  treeState = TreeState::WaitingForClear;
  scanSensors(testTimeMs);
  assert(maximumScanDurationUs == MAX_LANE_COUNT * SENSORS_PER_LANE * 4);
  testReadCostUs = 0;
  const auto gap = maximumScanGapUs;
  const auto duration = maximumScanDurationUs;
  command("SCAN_DIAGNOSTICS");
  assert(Serial.output.find("STATUS:SCAN:MAX_GAP_US:" + std::to_string(gap) +
      ":MAX_DURATION_US:" + std::to_string(duration)) != std::string::npos);
  std::cout << "Short-pulse capture and scan timing tests passed.\n";
}

void lightCacheTests() {
  setup();
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane) {
    for (uint8_t light = 0; light < LIGHTS_PER_LANE; ++light) {
      const auto pin = LIGHT_PINS[lane][light];
      assert(testOutputLevels[pin] == LOW);
      assert(testOutputWrites[pin] == 1);
    }
  }
  const auto pin = LIGHT_PINS[0][GreenLight];
  setLaneLight(0, GreenLight, false);
  assert(testOutputWrites[pin] == 1);
  setLaneLight(0, GreenLight, true);
  setLaneLight(0, GreenLight, true);
  assert(testOutputLevels[pin] == HIGH && testOutputWrites[pin] == 2);
  resetTest(RaceMode::HeadsUp);
  command("LIGHT_TEST:START");
  assert(testOutputLevels[pin] == LOW && testOutputWrites[pin] == 3);
  command("LIGHT_TEST:SET:1:GREEN:1");
  command("LIGHT_TEST:SET:1:GREEN:1");
  assert(testOutputLevels[pin] == HIGH && testOutputWrites[pin] == 4);
  command("LIGHT_TEST:STOP");
  assert(testOutputLevels[pin] == LOW && testOutputWrites[pin] == 5);
  turnOffAllLights();
  assert(testOutputWrites[pin] == 5);
  std::cout << "Light output cache tests passed.\n";
}

#ifndef DRAG_DUE_CAPTURE
void selectiveRaceScanTests() {
  resetTest(RaceMode::HeadsUp);
  stage(false);
  treeState = TreeState::RaceActive;
  activeLaneCount = 4;
  heatLaneMask = 1;
  splitLaneMask = 0;
  sensorMonitorEnabled = false;
  std::fill(std::begin(testPinReads), std::end(testPinReads), 0);
  scanSensors(0);
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane) {
    for (uint8_t sensor = 0; sensor < SENSORS_PER_LANE; ++sensor) {
      const bool expected = lane == 0 && sensor != Split1Sensor && sensor != Split2Sensor;
      assert(testPinReads[SENSOR_PINS[lane][sensor]] == (expected ? 1U : 0U));
    }
  }
  // Finish must remain detectable even if no speed-trap pulse was seen.
  lanes[0].launched = true;
  lanes[0].launchedAtUs = 1;
  testPinLevels[A3] = HIGH;
  testTimeMs = 10;
  scanSensors(testTimeMs);
  updateLaneRace(0);
  assert(lanes[0].finished && !lanes[0].crossedSpeedTrap);

  splitLaneMask = 1;
  std::fill(std::begin(testPinReads), std::end(testPinReads), 0);
  scanSensors(testTimeMs);
  assert(testPinReads[2] == 1 && testPinReads[3] == 1);
  heatLaneMask = 0x0f;
  splitLaneMask = 0;
  std::fill(std::begin(testPinReads), std::end(testPinReads), 0);
  scanSensors(testTimeMs);
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane)
    assert(testPinReads[SENSOR_PINS[lane][FinishSensor]] == 1);
  assert(testPinReads[2] == 0);
  heatLaneMask = 1;
  sensorMonitorEnabled = true;
  std::fill(std::begin(testPinReads), std::end(testPinReads), 0);
  scanSensors(testTimeMs);
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane)
    for (uint8_t sensor = 0; sensor < SENSORS_PER_LANE; ++sensor)
      assert(testPinReads[SENSOR_PINS[lane][sensor]] == 1);
  // Lane settings cannot be changed while the selective race scan is active.
  resetTest(RaceMode::HeadsUp);
  stage(false);
  treeState = TreeState::RaceActive;
  activeLaneCount = 4;
  heatLaneMask = 1;
  lanes[0].launched = lanes[1].launched = true;
  testPinLevels[A7] = HIGH;
  const char* setting = "SET:HEAT_LANES:1,2";
  char frame[64];
  snprintf(frame, sizeof(frame), "%s:%02X\n", setting, calculateChecksum(setting));
  Serial.input = frame;
  while (Serial.available()) loop();
  assert(heatLaneMask == 1 && !lanes[1].finished);
  drain();
  assert(Serial.output.find("ERROR:STATE:RACE_ACTIVE") != std::string::npos);
  Serial.input.clear();
  Serial.inputPosition = 0;
  setting = "SENSOR_MONITOR:START:2";
  snprintf(frame, sizeof(frame), "%s:%02X\n", setting, calculateChecksum(setting));
  Serial.input = frame;
  while (Serial.available()) loop();
  loop(); // Monitoring becomes full on the next scan, preserving current-loop edges.
  assert(sensorMonitorEnabled && sensors[1][FinishSensor].isRawBlocked());
  testPinLevels[A7] = LOW;
  // Opening monitoring must not erase a finish edge seen in the same loop.
  resetTest(RaceMode::HeadsUp);
  stage(false);
  treeState = TreeState::RaceActive;
  heatLaneMask = 1;
  lanes[0].launched = true;
  setting = "SENSOR_MONITOR:START:1";
  snprintf(frame, sizeof(frame), "%s:%02X\n", setting, calculateChecksum(setting));
  Serial.input = frame;
  while (Serial.available() > MAX_SERIAL_INPUT_BYTES_PER_LOOP) loop();
  testPinLevels[A3] = HIGH;
  loop();
  assert(lanes[0].finished && sensorMonitorEnabled);
  sensorMonitorEnabled = false;
  treeState = TreeState::WaitingForClear;
  std::fill(std::begin(testPinReads), std::end(testPinReads), 0);
  scanSensors(testTimeMs);
  for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane)
    for (uint8_t sensor = 0; sensor < SENSORS_PER_LANE; ++sensor)
      assert(testPinReads[SENSOR_PINS[lane][sensor]] == 1);
  testPinLevels[A3] = LOW;
  std::cout << "Selective race scan tests passed.\n";
}

void heartbeatQuietTests() {
  resetTest(RaceMode::HeadsUp);
  heartbeatQuiet = false;
  lastHeartbeatAtMs = 0;
  starterButtonMode = true;
  treeState = TreeState::StagingHold;
  startAuthorized = false;
  updateHeartbeat(1000);
  drain();
  assert(Serial.output.find("HB:") != std::string::npos);
  Serial.output.clear();
  startAuthorized = true;
  updateHeartbeat(2000);
  updateHeartbeat(3000);
  drain();
  assert(count(Serial.output, "HEARTBEAT_QUIET") == 1);
  assert(Serial.output.find("HB:3000") == std::string::npos);
  Serial.output.clear();
  treeState = TreeState::RaceActive;
  updateHeartbeat(4000);
  drain();
  assert(Serial.output.empty());
  treeState = TreeState::ShowingResults;
  updateHeartbeat(4001);
  drain();
  assert(Serial.output.find("HB:4001") != std::string::npos);
  Serial.output.clear();
  treeState = TreeState::StagingHold;
  starterButtonMode = false;
  updateHeartbeat(5000);
  drain();
  assert(count(Serial.output, "HEARTBEAT_QUIET") == 1);
  Serial.output.clear();
  treeState = TreeState::WaitingForAllLanes;
  updateHeartbeat(5001);
  drain();
  assert(Serial.output.find("HB:5001") != std::string::npos);
  std::cout << "Heartbeat quiet/resume tests passed.\n";
}
#endif

int main() {
  lightCacheTests();
  compactProtocolTests();
  assert(DragBoard::validPinMap());
#ifndef DRAG_DUE_CAPTURE
  selectiveRaceScanTests();
  heartbeatQuietTests();
  shortPulseTests();
#endif
  singleArmTests();
  starterTests();
  for (RaceMode mode : {RaceMode::HeadsUp, RaceMode::Bracket}) {
    resetTest(mode);
    for (uint8_t lane = 0; lane < MAX_LANE_COUNT; ++lane) {
      lanes[lane].launched = lanes[lane].finished = true;
      lanes[lane].launchedAtUs = 1000;
      lanes[lane].finishedAtUs = 10001000UL + lane;
      prepareElapsedResult(lane);
    }
    // Begin with no room at all, then drain one byte per polling iteration.
    for (uint8_t slot = 0; slot < SERIAL_QUEUE_CAPACITY; ++slot)
      assert(queueProtocolMessage("ACK:PING"));
    prepareRaceResults();
    enterState(TreeState::ShowingResults, 0);
    serviceRaceResults();
    assert(resultFieldCursor[0] == 0);
    testTimeMs = RESULT_HOLD_MS + 100;
    updateTree(testTimeMs);
    assert(treeState == TreeState::ShowingResults);
    drain();
    assert(droppedSerialMessageCount == 0);
    assert(count(Serial.output, ":ET:") == 4);
    assert(count(Serial.output, ":I1_NA:") == 4);
    assert(count(Serial.output, ":I2_NA:") == 4);
    assert(count(Serial.output, "RES:PLACE:") == 4);
    assert(count(Serial.output, "EV:TREE:RACE_COMPLETE:") == 1);
    assert(Serial.output.rfind("EV:TREE:RACE_COMPLETE:") > Serial.output.rfind("RES:"));
    assert(count(Serial.output, "RES:WINNER:") == (mode == RaceMode::Bracket ? 1 : 0));
  }

  resetTest(RaceMode::Bracket);
  treeState = TreeState::RaceActive;
  lanes[0].launched = lanes[0].finished = true;
  lanes[0].finishedAtUs = 10000000UL;
  prepareElapsedResult(0);
  drain();
  assert(count(Serial.output, ":ET:") == 1);
  assert(count(Serial.output, "RACE_COMPLETE") == 0);

  for (bool foul : {false, true}) {
    resetTest(RaceMode::Bracket);
    for (auto& lane : lanes) {
      lane.fouled = foul;
      lane.reactionAvailable = foul;
      lane.reactionUs = -1000;
    }
    prepareRaceResults();
    enterState(TreeState::ShowingResults, 0);
    drain();
    assert(count(Serial.output, "EV:TREE:RACE_COMPLETE:") == 1);
    assert(count(Serial.output, ":DNF:") == (foul ? 0 : 4));
    assert(count(Serial.output, ":FOUL:") == (foul ? 4 : 0));
    assert(count(Serial.output, "RES:NO_WINNER:") == (foul ? 0 : 1));
  }

  resetTest(RaceMode::Bracket);
  prepareRaceResults();
  enterState(TreeState::WaitingForAllLanes, 0);
  assert(!raceResultsPending);
  command("RESET");
  stage(false);
  for (const auto pair : {"1,2", "1,3", "1,4", "2,3", "2,4", "3,4"}) {
    command(std::string("SET:LANES:2:") + pair);
    assert(heatLaneMask == ((1U << (pair[0] - '1')) | (1U << (pair[2] - '1'))));
  }
  command("SET:LANES:2:2,3");
  for (const auto invalid : {"2:2,2", "2:3,2", "2:0,3", "2:2,5", "4:2,3", "2:2,3,4"}) {
    command(std::string("SET:LANES:") + invalid);
    assert(heatLaneMask == 6 && activeLaneCount == 2);
  }
  command("SET:HEAT_LANES:1");
  assert(heatLaneMask == 6);
  Serial1.writeQuota = 127;
  Serial1.output.clear();
  command("LIGHT_TEST:START:HUB75:2,3");
  loop();
  command("LIGHT_TEST:SET:3:GREEN:1");
  loop();
  assert(Serial1.output.substr(33, 8) == "00000020");
  command("LIGHT_TEST:STOP");
  loop();
  command("SET:HEAT_LANES:3");
  command("ARM:AUTO:13:HUB75");
  assert(raceArmed && panelLeft == 1 && panelRight == 2 && heatLaneMask == 4);
  command("RESET");
  command("SET:LANES:2");
  assert(heatLaneMask == 9);
  std::cout << "Firmware result delivery tests passed.\n";
  return 0;
}
