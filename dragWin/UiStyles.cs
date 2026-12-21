namespace DragWin;

internal sealed class TreeStartButton : Button
{
    public TreeStartButton() => UiStyles.ConfigurePrimaryButton(this, UiStyles.GreenAction);

    protected override void OnPaint(PaintEventArgs e)
    {
        if (Enabled || SystemInformation.HighContrast)
        {
            base.OnPaint(e);
            return;
        }

        // WinForms ignores the assigned foreground for disabled button text.
        e.Graphics.Clear(Color.FromArgb(226, 229, 232));
        ControlPaint.DrawBorder(e.Graphics, ClientRectangle, Color.FromArgb(204, 208, 212), ButtonBorderStyle.Solid);
        TextRenderer.DrawText(e.Graphics, Text, Font, ClientRectangle, Color.FromArgb(91, 98, 104),
            TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine);
    }
}

internal static class UiStyles
{
    public static readonly Color BlueAction = Color.FromArgb(31, 78, 121);
    public static readonly Color GreenAction = Color.FromArgb(31, 103, 67);

    public static void ConfigurePrimaryButton(Button button, Color accentColor)
    {
        button.FlatStyle = FlatStyle.Flat;
        button.UseVisualStyleBackColor = false;

        void ApplyContrast()
        {
            if (button.Enabled)
            {
                button.BackColor = accentColor;
                button.ForeColor = Color.White;
                button.FlatAppearance.BorderColor = ControlPaint.Dark(accentColor);
            }
            else
            {
                button.BackColor = Color.FromArgb(245, 246, 247);
                button.ForeColor = Color.FromArgb(54, 60, 66);
                button.FlatAppearance.BorderColor = Color.FromArgb(160, 166, 172);
            }
        }

        button.EnabledChanged += (_, _) => ApplyContrast();
        ApplyContrast();
    }

    public static void SetSplitterDistanceWhenSized(
        SplitContainer split,
        int preferredDistance,
        int minimumPanel1,
        int minimumPanel2)
    {
        var available = split.Orientation == Orientation.Vertical
            ? split.ClientSize.Width
            : split.ClientSize.Height;
        var maximumDistance = available - split.SplitterWidth - minimumPanel2;
        if (maximumDistance < minimumPanel1)
        {
            return;
        }

        split.SplitterDistance = Math.Clamp(
            preferredDistance,
            minimumPanel1,
            maximumDistance);
    }
}
