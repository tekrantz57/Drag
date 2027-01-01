namespace DragWin;

internal static class TreeOutput
{
    public static string? Problem(bool mirror, ControllerIdentity? controller, IEnumerable<int> lanes, LaneLayout? layout = null)
    {
        if (layout?.FirmwareProblem(controller) is { } problem) return problem;
        if (!mirror) return null;
        var minimum = controller switch
        {
            { Product: "DRAG_MC_DUE", Mcu: "SAM3X8E", ProtocolVersion: 13 } => new Version(0, 1, 7),
            { Product: "DRAG_MC", Mcu: "MEGA2560", ProtocolVersion: 13 } => new Version(0, 6, 14),
            _ => null
        };
        if (controller is null || minimum is null ||
            !Version.TryParse(controller.FirmwareVersion, out var version) || version < minimum)
            return "HUB75 requires protocol 13 and Mega 0.6.14 or Due 0.1.7 or newer. Update the controller or select Conventional in Race and Track Settings.";
        var pair = layout?.Count == 2 ? layout : new LaneLayout(2);
        if (lanes.Any(lane => !pair.Contains(lane)))
            return $"The HUB75 panel displays lanes {pair}. Select a two-lane layout or use Conventional output.";
        return null;
    }

    public static bool Confirm(IWin32Window owner, bool mirror, DragSerialClient client, IEnumerable<int> lanes, LaneLayout? layout = null)
    {
        var identity = client.CurrentControllerIdentity;
        if (Problem(mirror, identity, lanes, layout) is { } problem)
        {
            MessageBox.Show(owner, problem, "Tree output");
            return false;
        }
        if (!mirror || identity?.Mcu != "MEGA2560") return true;
        var generation = client.ConnectionGeneration;
        if (client.LevelShiftConfirmedGeneration == generation) return true;
        if (MessageBox.Show(owner,
            "Mega D18 outputs 5 V. Connecting it directly to Waveshare IO46 can damage the panel controller.\n\n" +
            "Is a 5 V to 3.3 V level shifter or voltage divider installed?",
            "Check HUB75 wiring", MessageBoxButtons.YesNo, MessageBoxIcon.Warning,
            MessageBoxDefaultButton.Button2) != DialogResult.Yes || generation != client.ConnectionGeneration)
            return false;
        client.LevelShiftConfirmedGeneration = generation;
        return true;
    }

    public static string[] Arm(bool manual, bool mirror)
    {
        var mode = manual ? "MANUAL" : "AUTO";
        return mirror ? ["ARM", mode, "13", "HUB75"] : ["ARM", mode];
    }
}
