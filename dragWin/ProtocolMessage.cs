using System.Globalization;
using System.Text;

namespace DragWin;

public sealed record ProtocolMessage(IReadOnlyList<string> Parts)
{
    public string Type => Parts.Count == 0 ? string.Empty : Parts[0];

    internal string ErrorDescription() =>
        Parts is ["ERROR", "SENSOR_CAPTURE_NOISE", "LANE", var lane, "SENSOR", var sensor, ..]
            ? $"Lane {lane} {sensor.Replace('_', ' ')} capture disabled. Check wiring, then Sensor Test > Reset Counts."
            : string.Join(':', Parts);

    public static ProtocolMessage Create(params string[] parts)
    {
        ArgumentNullException.ThrowIfNull(parts);

        if (parts.Length == 0 || parts.Any(string.IsNullOrWhiteSpace))
        {
            throw new ArgumentException("A message needs one or more nonempty parts.", nameof(parts));
        }

        if (parts.Any(part => part.Contains(':') || part.Contains('\r') || part.Contains('\n')))
        {
            throw new ArgumentException("Message parts cannot cotain colons or line endings.", nameof(parts));
        }

        if (parts.Any(part => part.Any(character => character is < ' ' or > '~')))
        {
            throw new ArgumentException("Message parts must contain printable ASCII only.", nameof(parts));
        }

        return new ProtocolMessage(parts);
    }

    public string Encode()
    {
        var payload = string.Join(':', Parts);
        return $"{payload}:{CalculateChecksum(payload):X2}";
    }

    public static bool TryParse(
        string line,
        out ProtocolMessage? message,
        out string error)
    {
        message = null;
        error = string.Empty;

        if (string.IsNullOrWhiteSpace(line))
        {
            error = "The line is empty.";
            return false;
        }

        line = line.TrimEnd('\r', '\n');
        if (line.Any(character => character is < ' ' or > '~'))
        {
            error = "The line contains non-printable or non-ASCII characters.";
            return false;
        }

        var checksumSeparator = line.LastIndexOf(':');
        if (checksumSeparator <= 0 || checksumSeparator == line.Length - 1)
        {
            error = "The checksum field is missing.";
            return false;
        }

        var payload = line[..checksumSeparator];
        var checksumText = line[(checksumSeparator + 1)..];
        if (checksumText.Length != 2 ||
            !byte.TryParse(
                checksumText,
                NumberStyles.AllowHexSpecifier,
                CultureInfo.InvariantCulture,
                out var receivedChecksum))
        {
            error = "The checksum must be two hexadecimal digits.";
            return false;
        }

        var expectedChecksum = CalculateChecksum(payload);
        if (receivedChecksum != expectedChecksum)
        {
            error = $"Checksum mismatch: received {receivedChecksum:X2}, expected {expectedChecksum:X2}.";
            return false;
        }

        var parts = payload.Split(':');
        if (parts.Any(string.IsNullOrWhiteSpace))
        {
            error = "Message parts cannot be empty.";
            return false;
        }

        // The checksum covers exactly the received bytes. Keep the rest of
        // DragWin (including sequence checks and the demo) on the long names.
        if (ExpandControllerFrame(parts) is not { } expanded)
        {
            error = "Invalid compact controller frame.";
            return false;
        }
        message = new ProtocolMessage(expanded);
        return true;
    }

    private static bool IsLane(string field) =>
        field.Length == 2 && field[0] == 'L' && field[1] is >= '1' and <= '4';

    private static bool Unsigned(string value) =>
        uint.TryParse(value, NumberStyles.None, CultureInfo.InvariantCulture, out _);

    private static string[]? ExpandControllerFrame(string[] fields)
    {
        if (fields[0] is "EV" or "RES")
        {
            if (fields.Length < 6 || fields[^4] != "S" || fields[^2] != "T" ||
                !Unsigned(fields[^3]) || !Unsigned(fields[^1]))
                return null;

            var type = fields[0] == "EV" ? "EVENT" : "RESULT";
            string[]? body = fields[..^4] switch
            {
                ["EV", "TREE", "WAITING_FOR_START", var token] when Unsigned(token) =>
                    ["EVENT", "TREE", "WAITING_FOR_START", token],
                ["EV", "TREE", var state] when state != "WAITING_FOR_START" => ["EVENT", "TREE", state],
                ["RES", "PLACE", "1" or "2" or "3" or "4", var lane] when IsLane(lane) =>
                    ["RESULT", "PLACE", fields[2], "LANE", lane[1..]],
                ["RES", "WINNER", var lane] when IsLane(lane) => ["RESULT", "WINNER", "LANE", lane[1..]],
                ["RES", "NO_WINNER"] => ["RESULT", "NO_WINNER"],
                ["EV", var lane, "RT", var rt] when IsLane(lane) &&
                    int.TryParse(rt, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out _) =>
                    ["EVENT", "LANE", lane[1..], "REACTION_US", rt],
                ["RES", var lane, "ET" or "I1" or "I2" or "TRAP" or "MPH100" or "BO", var value]
                    when IsLane(lane) && Unsigned(value) =>
                    ["RESULT", "LANE", lane[1..], ExpandLaneField(fields[2]), value],
                ["EV", var lane, "A1" or "A2" or "A3" or "PRO_AMBERS" or "GREEN" or "FOUL" or "SPEED_TRAP"]
                    when IsLane(lane) => [type, "LANE", lane[1..], ExpandLaneField(fields[2])],
                ["RES", var lane, "VALID" or "DNF" or "I1_NA" or "I2_NA" or "ET_NA" or "MPH_NA" or "MPH_INVALID"]
                    when IsLane(lane) => [type, "LANE", lane[1..], ExpandLaneField(fields[2])],
                _ => null
            };
            return body is null ? null : [.. body, "SEQ", fields[^3], "MS", fields[^1]];
        }

        return fields switch
        {
            ["HELLO", _, _, "PROTO", "13", "MCU", _, "LANES", _, "HEAT", var heat] =>
                [.. fields[..9], "HEAT_LANES", heat],
            ["HB", var ms, "S", var seq, "STATE", var state, "TOKEN", var token]
                when Unsigned(ms) && Unsigned(seq) && Unsigned(token) =>
                ["HEARTBEAT", ms, "SEQ", seq, "STATE", state, "START_TOKEN", token],
            ["SN", var lane, var name, "IN", var installed, "CAP", var capture, "BLK", var blocked,
                "RAW", var raw, "E", var edges, "US", var width]
                when Unsigned(edges) && (width == "NONE" || Unsigned(width)) =>
                ["SENSOR", lane, name, "INSTALLED", installed, "CAPTURE", capture, "BLOCKED", blocked,
                    "RAW", raw, "EDGES", edges, "PULSE_US", width],
            ["ST", "TREE", var state, var mode, var count, var heat, var track, var trap] =>
                ["STATUS", "TREE", state, "MODE", mode, "LANES", count, "HEAT_LANES", heat,
                    "TRACK_IN_X1000", track, "TRAP_IN_X1000", trap],
            ["ST", "SETTINGS", "TREE", var tree, "DELAY", var delay, "STAGING", var staging] =>
                ["STATUS", "SETTINGS", "TREE", tree, "STAGED_DELAY_MS", delay, "STAGING_MODE", staging],
            ["ST", var lane, "DIAL", var dial, "PRE", var pre, "LATCH", var latch, "STG", var stage,
                "TRAP", var trap, "FIN", var finish, "FOUL", var foul, "DONE", var done] when IsLane(lane) =>
                ["STATUS", "LANE", lane[1..], "DIAL_MS", dial, "PRESTAGE", pre, "PRESTAGE_LATCHED", latch,
                    "STAGE", stage, "SPEED_TRAP", trap, "FINISH", finish, "FOUL", foul, "FINISHED", done],
            ["HB" or "SN" or "ST", ..] => null,
            _ => fields
        };
    }

    private static string ExpandLaneField(string field) => field switch
    {
        "A1" => "AMBER_1",
        "A2" => "AMBER_2",
        "A3" => "AMBER_3",
        "ET" => "ELAPSED_US",
        "ET_NA" => "ELAPSED_UNAVAILABLE",
        "BO" => "BREAKOUT_US",
        "I1" => "INTERVAL_1_US",
        "I2" => "INTERVAL_2_US",
        "I1_NA" => "INTERVAL_1_UNAVAILABLE",
        "I2_NA" => "INTERVAL_2_UNAVAILABLE",
        "TRAP" => "SPEED_TRAP_US",
        "MPH100" => "SPEED_MPH_X100",
        "MPH_INVALID" => "SPEED_INVALID",
        "MPH_NA" => "SPEED_UNAVAILABLE",
        _ => field
    };

    public static byte CalculateChecksum(string payload)
    {
        ArgumentNullException.ThrowIfNull(payload);

        byte checksum = 0;
        foreach (var value in Encoding.ASCII.GetBytes(payload))
        {
            checksum ^= value;
        }

        return checksum;
    }
}
