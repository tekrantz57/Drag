using DragWin;

internal static class CompactProtocolTests
{
    public static void Run()
    {
        static string Wire(string payload) => $"{payload}:{ProtocolMessage.CalculateChecksum(payload):X2}";
        static void Parse(string compact, string expected)
        {
            var line = Wire(compact);
            if (line.Length > 70 || !ProtocolMessage.TryParse(line, out var message, out _) ||
                string.Join(':', message!.Parts) != expected)
                throw new Exception($"Could not expand {line} to {expected}");
        }

        Parse("HELLO:DRAG_MC_DUE:0.1.5:PROTO:13:MCU:SAM3X8E:LANES:4:HEAT:1,2,3,4",
            "HELLO:DRAG_MC_DUE:0.1.5:PROTO:13:MCU:SAM3X8E:LANES:4:HEAT_LANES:1,2,3,4");
        Parse("HB:4294967295:S:4294967295:STATE:WAITING_FOR_ALL_LANES:TOKEN:65535",
            "HEARTBEAT:4294967295:SEQ:4294967295:STATE:WAITING_FOR_ALL_LANES:START_TOKEN:65535");
        Parse("SN:4:INTERVAL_1:IN:1:CAP:1:BLK:1:RAW:1:E:4294967295:US:4294967295",
            "SENSOR:4:INTERVAL_1:INSTALLED:1:CAPTURE:1:BLOCKED:1:RAW:1:EDGES:4294967295:PULSE_US:4294967295");
        Parse("ST:TREE:WAITING_FOR_ALL_LANES:HEADS_UP:4:1,2,3,4:10000000:9999999",
            "STATUS:TREE:WAITING_FOR_ALL_LANES:MODE:HEADS_UP:LANES:4:HEAT_LANES:1,2,3,4:TRACK_IN_X1000:10000000:TRAP_IN_X1000:9999999");
        Parse("ST:L4:DIAL:60000:PRE:1:LATCH:1:STG:0:TRAP:1:FIN:0:FOUL:0:DONE:1",
            "STATUS:LANE:4:DIAL_MS:60000:PRESTAGE:1:PRESTAGE_LATCHED:1:STAGE:0:SPEED_TRAP:1:FINISH:0:FOUL:0:FINISHED:1");
        Parse("ST:SETTINGS:TREE:FULL:DELAY:5000:STAGING:BOTH_BLOCKED",
            "STATUS:SETTINGS:TREE:FULL:STAGED_DELAY_MS:5000:STAGING_MODE:BOTH_BLOCKED");
        foreach (var (wire, expanded) in new[]
        {
            ("EV:TREE:WAITING_FOR_START:42", "EVENT:TREE:WAITING_FOR_START:42"),
            ("EV:TREE:RACE_COMPLETE", "EVENT:TREE:RACE_COMPLETE"),
            ("EV:L1:A1", "EVENT:LANE:1:AMBER_1"), ("EV:L4:GREEN", "EVENT:LANE:4:GREEN"),
            ("EV:L4:RT:-2147483648", "EVENT:LANE:4:REACTION_US:-2147483648"),
            ("EV:L4:FOUL", "EVENT:LANE:4:FOUL"), ("RES:L1:DNF", "RESULT:LANE:1:DNF"),
            ("RES:L1:I1:123", "RESULT:LANE:1:INTERVAL_1_US:123"),
            ("RES:L4:I2_NA", "RESULT:LANE:4:INTERVAL_2_UNAVAILABLE"),
            ("RES:L4:MPH100:5500", "RESULT:LANE:4:SPEED_MPH_X100:5500"),
            ("RES:L4:MPH_INVALID", "RESULT:LANE:4:SPEED_INVALID"),
            ("RES:L4:MPH_NA", "RESULT:LANE:4:SPEED_UNAVAILABLE"),
            ("RES:L4:TRAP:888000", "RESULT:LANE:4:SPEED_TRAP_US:888000"),
            ("RES:L4:ET:920000", "RESULT:LANE:4:ELAPSED_US:920000"),
            ("RES:L4:BO:9000", "RESULT:LANE:4:BREAKOUT_US:9000"),
            ("RES:PLACE:1:L4", "RESULT:PLACE:1:LANE:4"),
            ("RES:WINNER:L4", "RESULT:WINNER:LANE:4"), ("RES:NO_WINNER", "RESULT:NO_WINNER")
        })
        {
            Parse(wire + ":S:4294967295:T:4294967295", expanded + ":SEQ:4294967295:MS:4294967295");
        }
        foreach (var malformed in new[] { "EV:L1:GREEN", "RES:L5:DNF:S:1:T:2", "RES:L4:ET:4x:S:1:T:2",
            "EV:L4:FOUL:S:4294967296:T:2", "HB:0:S:1", "ST:TREE", "SN:1:STAGE" })
            if (ProtocolMessage.TryParse(Wire(malformed), out _, out _))
                throw new Exception($"Accepted malformed payload {malformed}");
        if (ProtocolMessage.TryParse(Wire("EV:L1:A1:S:1:T:1").Replace("A1", "A2"), out _, out _))
            throw new Exception("Altered wire frame passed checksum.");
        Parse("EV:L1:A2:S:0:T:0", "EVENT:LANE:1:AMBER_2:SEQ:0:MS:0");
        Parse("EVENT:LANE:1:GREEN:SEQ:1:MS:2", "EVENT:LANE:1:GREEN:SEQ:1:MS:2");
        foreach (int version in new[] { 11, 12, 13, 14 })
        {
            var board = new ControllerIdentity("DRAG_MC", "test", version, "MEGA2560");
            if (DragSerialClient.SupportsRaceSetup(board) != (version is 12 or 13))
                throw new Exception($"Incorrect setup support for version {version}");
        }
        foreach (var command in new[] { "SETUP:BEGIN", "ARM:MANUAL", "ARM:AUTO", "SET:DIAL:4:900" })
        {
            var parts = command.Split(':');
            var tagged = command.StartsWith("SET:", StringComparison.Ordinal) ? command : command + ":13";
            if (string.Join(':', DragSerialClient.SetupFrame(parts, 12)) != command ||
                string.Join(':', DragSerialClient.SetupFrame(parts, 13)) != tagged)
                throw new Exception($"Setup framing failed for {command}");
        }
        Console.WriteLine("Compact protocol and compatibility tests passed.");
    }
}
