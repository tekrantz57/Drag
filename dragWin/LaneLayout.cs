namespace DragWin;

// Bit zero is physical lane 1. A heat may use only a subset of this layout.
internal sealed record LaneLayout
{
    public const int Outer = 9;
    public const int All = 15;
    public int Mask { get; }
    public int[] Lanes => Enumerable.Range(1, 4).Where(Contains).ToArray();
    public int Count => Mask == All ? 4 : 2;
    public bool Contains(int lane) => lane is >= 1 and <= 4 && (Mask & (1 << (lane - 1))) != 0;
    public string Pair => string.Join(',', Lanes);
    public bool CustomPair => Mask is not (Outer or All);
    public override string ToString() => Mask == All ? "All four" : string.Join(" and ", Lanes);

    public static bool IsPair(int mask) => mask is 3 or 5 or 9 or 6 or 10 or 12;

    public LaneLayout(int count, int pairMask = Outer)
    {
        Mask = count switch
        {
            4 => All,
            2 when IsPair(pairMask) => pairMask,
            _ => throw new ArgumentException("Select two distinct physical lanes or all four.")
        };
    }

    public void Populate(ComboBox selector)
    {
        selector.Items.Add(new LaneLayout(4));
        foreach (var mask in new[] { 3, 5, 9, 6, 10, 12 })
            selector.Items.Add(new LaneLayout(2, mask));
        selector.SelectedItem = this;
    }

    public string[] SetupCommand() => CustomPair
        ? ["SET", "LANES", "2", Pair]
        : ["SET", "LANES", Count == 4 ? "4" : "2"];

    public string? FirmwareProblem(ControllerIdentity? controller)
    {
        if (!CustomPair) return null;
        var minimum = controller switch
        {
            { Product: "DRAG_MC_DUE", Mcu: "SAM3X8E", ProtocolVersion: 13 } => new Version(0, 1, 8),
            { Product: "DRAG_MC", Mcu: "MEGA2560", ProtocolVersion: 13 } => new Version(0, 6, 15),
            _ => null
        };
        return minimum is not null && Version.TryParse(controller?.FirmwareVersion, out var version) && version >= minimum
            ? null : "Selectable lane pairs require Mega 0.6.15 or Due 0.1.8 or newer. Update the controller firmware first.";
    }
}
