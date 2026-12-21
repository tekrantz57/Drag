using System.Globalization;

namespace DragWin;

public sealed class PassResultsForm : Form
{
    private readonly DragSerialClient client;
    private readonly DataGridView resultsGrid = new()
    {
        Dock = DockStyle.Fill,
        ReadOnly = true,
        AllowUserToAddRows = false,
        AllowUserToDeleteRows = false,
        AllowUserToResizeRows = false,
        AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill,
        BackgroundColor = SystemColors.Window,
        BorderStyle = BorderStyle.Fixed3D,
        RowHeadersVisible = false,
        SelectionMode = DataGridViewSelectionMode.FullRowSelect,
        ClipboardCopyMode = DataGridViewClipboardCopyMode.EnableAlwaysIncludeHeaderText
    };
    private readonly Label sessionSummary = new()
    {
        AutoSize = true,
        ForeColor = SystemColors.GrayText,
        Text = "No passes armed"
    };
    private readonly Dictionary<int, PassLaneResult> currentResults = [];
    private readonly Button clearButton = new() { Text = "Clear", AutoSize = true, MinimumSize = new Size(70, 28) };
    private readonly Button armNextButton = new() { Text = "Arm Next Pass", AutoSize = true, Enabled = false, MinimumSize = new Size(140, 32) };
    private readonly FlowLayoutPanel practiceBar = new() { Dock = DockStyle.Fill, AutoSize = true, Padding = new Padding(0, 0, 0, 6) };
    private readonly Label practiceLabel = new() { AutoSize = true, Anchor = AnchorStyles.Left };
    private readonly NumericUpDown[] nextDials = new NumericUpDown[4];
    internal event Action<int, decimal>? DialChanged;
    internal event Action? PassStateChanged;
    internal event Action<bool>? ArmNextRequested;
    internal bool PassActive => !passInterrupted && currentResults.Values.Any(result => !result.Complete);
    private readonly TreeStartButton startTreeButton = new()
    {
        Text = "Start Tree",
        AutoSize = true,
        MinimumSize = new Size(110, 32),
        Visible = false,
        Enabled = false
    };
    private bool currentPassSimulated;
    private bool passInterrupted;
    private bool passStarted;
    private volatile bool passAcceptEvents = true;
    private int passConnectionGeneration;
    private DateTimeOffset passArmedAt;
    private readonly Button finishButton = new() { Text = "Last Pass", AutoSize = true, Enabled = false };
    private PassFinishResult? finishResult;
    private PassFinishForm? finishForm;
    private IReadOnlyDictionary<int, int>? passDials;
    public event EventHandler? StartTreeRequested;
    private bool voiceAnnouncementsEnabled;
    private string speechVoiceName;
    private SpeechBackendMode speechBackend;
    private bool passResultAnnounced;
    private int passNumber;

    public PassResultsForm(
        DragSerialClient client,
        bool voiceAnnouncementsEnabled,
        string speechVoiceName,
        SpeechBackendMode speechBackend)
    {
        this.client = client;
        this.voiceAnnouncementsEnabled = voiceAnnouncementsEnabled;
        this.speechVoiceName = speechVoiceName;
        this.speechBackend = speechBackend;
        Text = "Practice Pass Results";
        MinimumSize = new Size(980, 420);
        Size = new Size(1280, 560);
        StartPosition = FormStartPosition.CenterParent;

        AddColumn("Pass", "Pass", 35);
        AddColumn("Time", "Time", 55);
        AddColumn("Lane", "Lane", 35);
        AddColumn("Reaction", "RT", 48);
        AddColumn("Elapsed", "ET", 48);
        AddColumn("Split1", "Interval 1", 48);
        AddColumn("Split2", "Interval 2", 48);
        resultsGrid.Columns["Split1"]!.Visible = false;
        resultsGrid.Columns["Split2"]!.Visible = false;
        AddColumn("TrapToFinish", "Trap-Finish", 58);
        AddColumn("Speed", "MPH", 50);
        AddColumn("Place", "Place", 38);
        AddColumn("Outcome", "Outcome", 100);
        AddColumn("Source", "Source", 65);

        UiStyles.ConfigurePrimaryButton(armNextButton, UiStyles.BlueAction);
        practiceBar.Controls.Add(practiceLabel);
        armNextButton.Click += (_, _) =>
        {
            if (armNextButton.Enabled && !PassActive) ArmNextRequested?.Invoke(currentPassSimulated);
        };
        for (int i = 0; i < nextDials.Length; i++)
        {
            var lane = i + 1;
            var group = new FlowLayoutPanel
            {
                AutoSize = true,
                AutoSizeMode = AutoSizeMode.GrowAndShrink,
                FlowDirection = FlowDirection.TopDown,
                WrapContents = false,
                Margin = new Padding(0, 0, 12, 0)
            };
            group.Controls.Add(new Label { Text = $"Lane {lane}", AutoSize = true, ForeColor = UiStyles.BlueAction });
            var dial = nextDials[i] = new NumericUpDown
            {
                DecimalPlaces = 3,
                Increment = 0.001M,
                Minimum = 0.100M,
                Maximum = 60M,
                Width = 104,
                TextAlign = HorizontalAlignment.Right,
                AccessibleName = $"Lane {lane} practice dial-in (seconds)"
            };
            dial.ValueChanged += (_, _) => DialChanged?.Invoke(lane, dial.Value);
            group.Controls.Add(dial);
            practiceBar.Controls.Add(group);
        }
        practiceBar.Controls.Add(armNextButton);
        armNextButton.Anchor = AnchorStyles.Bottom;
        var closeButton = new Button { Text = "Close", AutoSize = true, MinimumSize = new Size(80, 28) };
        clearButton.Click += (_, _) => ClearResults();
        closeButton.Click += (_, _) => Close();
        finishButton.Click += (_, _) => ShowFinish();
        Disposed += (_, _) => finishForm?.Dispose();
        startTreeButton.Click += (_, _) =>
        {
            if (!startTreeButton.Enabled) return;
            startTreeButton.Enabled = false;
            StartTreeRequested?.Invoke(this, EventArgs.Empty);
        };

        var header = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            AutoSize = true,
            ColumnCount = 2,
            Padding = new Padding(0, 0, 0, 6)
        };
        header.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        header.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
        header.Controls.Add(new Label
        {
            Text = "Pass Results",
            AutoSize = true,
            Font = new Font(SystemFonts.DefaultFont.FontFamily, 14, FontStyle.Bold)
        }, 0, 0);
        header.Controls.Add(sessionSummary, 1, 0);

        var footer = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            AutoSize = true,
            ColumnCount = 4,
            Padding = new Padding(0, 8, 0, 0)
        };
        footer.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
        footer.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
        footer.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
        footer.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
        footer.Controls.Add(clearButton, 0, 0);
        footer.Controls.Add(finishButton, 1, 0);
        footer.Controls.Add(startTreeButton, 2, 0);
        footer.Controls.Add(closeButton, 3, 0);

        var layout = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            RowCount = 4,
            ColumnCount = 1,
            Padding = new Padding(12)
        };
        layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        layout.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
        layout.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        layout.Controls.Add(header, 0, 0);
        layout.Controls.Add(practiceBar, 0, 1);
        layout.Controls.Add(resultsGrid, 0, 2);
        layout.Controls.Add(footer, 0, 3);
        Controls.Add(layout);
        CancelButton = closeButton;

        client.MessageReceived += ClientOnMessageReceived;
        client.ProtocolError += ClientOnProtocolError;
        FormClosed += (_, _) =>
        {
            client.MessageReceived -= ClientOnMessageReceived;
            client.ProtocolError -= ClientOnProtocolError;
        };
    }

    internal void UpdatePracticeControls(IReadOnlyDictionary<int, int> dials, bool bracket, bool controllerReady, bool busy)
    {
        var active = PassActive;
        practiceLabel.Text = dials.Count == 0 ? "No lanes selected" : bracket ? "Practice dial-ins (s)" : "Heads-up";
        for (int i = 0; i < nextDials.Length; i++)
        {
            var selected = dials.TryGetValue(i + 1, out var milliseconds);
            var dial = nextDials[i];
            dial.Parent!.Visible = selected;
            dial.Visible = bracket;
            dial.Enabled = selected && bracket && !active && !busy;
            if (selected && dial.Value != milliseconds / 1000M) dial.Value = milliseconds / 1000M;
        }
        clearButton.Enabled = !active && !busy;
        armNextButton.Text = currentPassSimulated ? "Next Demo Pass" : "Arm Next Pass";
        armNextButton.Enabled = !busy && !active && dials.Count > 0 && (currentPassSimulated || controllerReady);
    }

    public void BeginPass(
        IReadOnlyCollection<int> lanes,
        IReadOnlyCollection<int> splitSensorLanes,
        bool simulated = false,
        IReadOnlyDictionary<int, int>? dialMilliseconds = null,
        bool awaitingArm = false)
    {
        ArgumentNullException.ThrowIfNull(lanes);
        if (lanes.Count == 0)
        {
            throw new ArgumentException("At least one lane is required.", nameof(lanes));
        }

        MarkIncompleteRows();
        if (!awaitingArm) ClearFinish();
        passDials = dialMilliseconds?.ToDictionary(pair => pair.Key, pair => pair.Value);
        currentPassSimulated = simulated;
        passInterrupted = false;
        passStarted = false;
        passAcceptEvents = !awaitingArm;
        passConnectionGeneration = client.ConnectionGeneration;
        passArmedAt = DateTimeOffset.Now;
        startTreeButton.Enabled = false;
        currentResults.Clear();
        passResultAnnounced = false;
        passNumber++;
        if (lanes.Any(splitSensorLanes.Contains))
        {
            resultsGrid.Columns["Split1"]!.Visible = true;
            resultsGrid.Columns["Split2"]!.Visible = true;
        }
        var startedAt = DateTime.Now;
        foreach (var lane in lanes.Order())
        {
            var rowIndex = resultsGrid.Rows.Add(
                passNumber,
                startedAt.ToString("HH:mm:ss", CultureInfo.CurrentCulture),
                lane,
                "",
                "",
                "",
                "",
                "",
                "",
                "",
                "Armed",
                simulated ? "Simulated" : "Controller");
            currentResults[lane] = new PassLaneResult(resultsGrid.Rows[rowIndex])
            {
                SplitSensorsEnabled = splitSensorLanes.Contains(lane)
            };
            UpdateRow(currentResults[lane]);
        }
        sessionSummary.BackColor = Color.Transparent;
        sessionSummary.ForeColor = SystemColors.GrayText;
        sessionSummary.Text =
            $"Pass {passNumber}  |  Lane{(lanes.Count == 1 ? "" : "s")} {string.Join(", ", lanes.Order())}";
        PassStateChanged?.Invoke();
        if (!awaitingArm) Speak(RaceAnnouncementText.PracticeArmed(lanes));
    }

    public void UpdateAnnouncementSettings(
        bool enabled,
        string voiceName,
        SpeechBackendMode backend)
    {
        voiceAnnouncementsEnabled = enabled;
        speechVoiceName = voiceName;
        speechBackend = backend;
    }

    public void UpdateTreeStartState(bool manualMode, bool canStart)
    {
        startTreeButton.Visible = manualMode && passNumber > 0 && !currentPassSimulated;
        startTreeButton.Enabled = manualMode && passNumber > 0 && !currentPassSimulated && !passInterrupted && canStart;
    }

    public void ProcessMessages(IEnumerable<ProtocolMessage> messages)
    {
        foreach (var message in messages)
        {
            ProcessMessage(message);
        }
    }

    private void AddColumn(string name, string header, float fillWeight) =>
        resultsGrid.Columns.Add(new DataGridViewTextBoxColumn
        {
            Name = name,
            HeaderText = header,
            FillWeight = fillWeight,
            SortMode = DataGridViewColumnSortMode.NotSortable
        });

    private void ClientOnMessageReceived(object? sender, ProtocolMessage message)
    {
        if (message.Type is not ("EVENT" or "RESULT" or "ERROR" or "HEARTBEAT" or "ACK") ||
            IsDisposed || !IsHandleCreated)
        {
            return;
        }

        BeginInvoke(() => ProcessMessage(message));
    }

    private void ClientOnProtocolError(object? sender, string error)
    {
        if (!IsDisposed && IsHandleCreated)
            BeginInvoke(() => InterruptPass(error));
    }

    internal void CheckControllerConnection()
    {
        if (IsDisposed || !HasActiveControllerPass()) return;
        if (!client.IsConnected || client.ConnectionGeneration != passConnectionGeneration ||
            DateTimeOffset.Now - (client.LastFrameReceivedAt ?? passArmedAt) > TimeSpan.FromSeconds(100))
            InterruptPass("Controller connection lost.");
    }

    private bool HasActiveControllerPass() => !currentPassSimulated && PassActive;

    private void InterruptPass(string reason)
    {
        if (!HasActiveControllerPass()) return;
        passInterrupted = true;
        startTreeButton.Enabled = false;
        sessionSummary.Text = $"Pass interrupted: {reason}";
        sessionSummary.BackColor = Color.MistyRose;
        sessionSummary.ForeColor = Color.DarkRed;
        foreach (var result in currentResults.Values)
            result.Row.Cells["Outcome"].Value = "Interrupted";
        PassStateChanged?.Invoke();
    }

    internal void ConfirmArm()
    {
        if (!HasActiveControllerPass()) return;
        ClearFinish();
        Speak(RaceAnnouncementText.PracticeArmed(currentResults.Keys));
    }
    internal void AcceptArmEvents() => passAcceptEvents = true;
    internal void SetupFailed(string reason) => InterruptPass(reason);

    private void ProcessMessage(ProtocolMessage message)
    {
        if (HasActiveControllerPass() && client.ConnectionGeneration != passConnectionGeneration)
            InterruptPass("Controller connection changed.");
        if (!PassActive) return;
        if (!passAcceptEvents && message.Type is "EVENT" or "RESULT") return;
        if (message.Type == "ERROR" && message.Parts.Count > 1 &&
            message.Parts[1] is "SERIAL_QUEUE_DROPPED" or "SENSOR_CAPTURE_NOISE" ||
            message.Type == "HEARTBEAT" && message.Parts.Contains("WAITING_FOR_CLEAR"))
        {
            InterruptPass(message.Type == "ERROR" ? message.ErrorDescription() :
                "Controller ended the pass without delivering complete results.");
            return;
        }
        if (message.Parts.Count == 2 && message.Type == "ACK" && message.Parts[1] == "RESET")
            InterruptPass("Controller reset during the pass.");
        if (message.Type == "EVENT" && message.Parts.Count >= 3 && message.Parts[1] == "TREE")
        {
            if (message.Parts[2] is "BRACKET_START" or "HEADS_UP_START") passStarted = true;
            if (message.Parts[2] == "WAITING_FOR_CLEAR")
                InterruptPass("Controller ended the pass without delivering complete results.");
        }
        if (passInterrupted) return;
        if (message.Parts.Count >= 4 &&
            message.Parts[1] == "LANE" &&
            int.TryParse(message.Parts[2], out var lane) &&
            currentResults.TryGetValue(lane, out var result))
        {
            var kind = message.Parts[3];
            if (message.Type == "EVENT" && kind == "REACTION_US" &&
                TryReadValue(message, out var reactionUs))
            {
                result.ReactionUs = reactionUs;
            }
            else if (message.Type == "EVENT" && kind == "FOUL")
            {
                result.Fouled = true;
            }
            else if (message.Type == "RESULT" && kind == "ELAPSED_US" &&
                     TryReadValue(message, out var elapsedUs))
            {
                result.ElapsedUs = elapsedUs;
            }
            else if (message.Type == "RESULT" && kind == "SPEED_MPH_X100" &&
                     TryReadValue(message, out var speedMphX100))
            {
                result.SpeedMphX100 = speedMphX100;
            }
            else if (message.Type == "RESULT" && kind == "INTERVAL_1_US" &&
                     TryReadValue(message, out var split1Us))
            {
                result.Split1Us = split1Us;
            }
            else if (message.Type == "RESULT" && kind == "INTERVAL_2_US" &&
                     TryReadValue(message, out var split2Us))
            {
                result.Split2Us = split2Us;
            }
            else if (message.Type == "RESULT" && kind == "SPEED_TRAP_US" &&
                     TryReadValue(message, out var speedTrapUs))
            {
                result.SpeedTrapUs = speedTrapUs;
            }
            else if (message.Type == "RESULT" && kind == "INTERVAL_1_UNAVAILABLE")
            {
                result.Split1Unavailable = true;
            }
            else if (message.Type == "RESULT" && kind == "INTERVAL_2_UNAVAILABLE")
            {
                result.Split2Unavailable = true;
            }
            else if (message.Type == "RESULT" && kind == "BREAKOUT_US" &&
                     TryReadValue(message, out var breakoutUs))
            {
                result.BreakoutUs = breakoutUs;
            }
            else if (message.Type == "RESULT" && kind == "VALID")
            {
                result.Valid = true;
            }
            else if (message.Type == "RESULT" && kind == "DNF")
            {
                result.DidNotFinish = true;
            }
            else if (message.Type == "RESULT" && kind == "ELAPSED_UNAVAILABLE")
            {
                result.ElapsedUnavailable = true;
            }
            else if (message.Type == "RESULT" && kind == "SPEED_UNAVAILABLE")
            {
                result.SpeedUnavailable = true;
            }
            else if (message.Type == "RESULT" && kind == "SPEED_INVALID")
            {
                result.SpeedInvalid = true;
            }
            UpdateRow(result);
        }

        if (message.Type == "RESULT" && message.Parts.Count >= 5 &&
            message.Parts[1] == "PLACE" &&
            int.TryParse(message.Parts[2], out var place) &&
            message.Parts[3] == "LANE" &&
            int.TryParse(message.Parts[4], out var placedLane) &&
            currentResults.TryGetValue(placedLane, out var placedResult))
        {
            placedResult.Place = place;
            UpdateRow(placedResult);
        }
        else if (message.Type == "RESULT" && message.Parts.Count >= 4 &&
                 message.Parts[1] == "WINNER" &&
                 message.Parts[2] == "LANE" &&
                 int.TryParse(message.Parts[3], out var winningLane) &&
                 currentResults.TryGetValue(winningLane, out var winningResult))
        {
            winningResult.Winner = true;
            UpdateRow(winningResult);
        }

        if (message.Type == "EVENT" && message.Parts.Count >= 3 &&
            message.Parts[1] == "TREE" && message.Parts[2] == "RACE_COMPLETE" && currentResults.Count > 0)
        {
            if (!currentPassSimulated && (!passStarted ||
                currentResults.Values.Any(result => !result.Fouled && !result.DidNotFinish && !result.ElapsedUs.HasValue)))
            {
                InterruptPass("Missing or inconsistent lane results.");
                return;
            }
            foreach (var laneResult in currentResults.Values)
            {
                laneResult.Complete = true;
                UpdateRow(laneResult);
            }
            PassStateChanged?.Invoke();
            if (!passResultAnnounced)
            {
                ClearFinish();
                finishResult = new PassFinishResult($"Practice - Pass {passNumber}", currentPassSimulated,
                    currentResults.OrderBy(item => item.Key).Select(item =>
                    {
                        var value = item.Value;
                        var outcome = (value.Winner ? "Winner / " : "") + value.Row.Cells["Outcome"].Value;
                        if (value.Winner && !value.Fouled && !value.BreakoutUs.HasValue && !value.DidNotFinish)
                            outcome = "Winner";
                        return new FinishLaneResult(item.Key, "", "", outcome, value.ReactionUs,
                            value.ElapsedUs, value.SpeedMphX100,
                            passDials is not null && passDials.TryGetValue(item.Key, out var dial) ? dial : null,
                            value.SplitSensorsEnabled, value.Split1Us, value.Split2Us,
                            value.Winner, RedLight: value.Fouled, Breakout: value.BreakoutUs.HasValue,
                            DidNotFinish: value.DidNotFinish, SpeedInvalid: value.SpeedInvalid);
                    }).ToArray());
                finishButton.Enabled = true;
                if (Visible) ShowFinish();
                passResultAnnounced = true;
                Speak(RaceAnnouncementText.PracticeComplete(currentResults.Select(item =>
                    new PracticeAnnouncementResult(
                        item.Key,
                        item.Value.ElapsedUs,
                        item.Value.SpeedMphX100,
                        item.Value.Fouled,
                        item.Value.BreakoutUs.HasValue,
                        item.Value.DidNotFinish))));
            }
        }
        else if (message.Type == "EVENT" && message.Parts.Count >= 3 &&
                 message.Parts[1] == "TREE" && message.Parts[2] == "STAGING_ABORTED")
        {
            foreach (var laneResult in currentResults.Values)
            {
                laneResult.Row.Cells["Outcome"].Value = "Staging aborted";
                laneResult.Row.DefaultCellStyle.BackColor = Color.FromArgb(255, 244, 214);
            }
            Speak("Staging aborted. Please restage.");
        }
    }

    private void Speak(string phrase)
    {
        if (voiceAnnouncementsEnabled)
        {
            SpeechAnnouncer.SpeakAsync(phrase, speechVoiceName, speechBackend);
        }
    }

    private static bool TryReadValue(ProtocolMessage message, out long value)
    {
        value = 0;
        return message.Parts.Count > 4 && long.TryParse(message.Parts[4], out value);
    }

    private static void UpdateRow(PassLaneResult result)
    {
        result.Row.Cells["Reaction"].Value = FormatSeconds(result.ReactionUs);
        result.Row.Cells["Elapsed"].Value = result.ElapsedUnavailable
            ? "N/A"
            : FormatSeconds(result.ElapsedUs);
        result.Row.Cells["Split1"].Value = FormatSplit(
            result.Split1Us, result.Split1Unavailable, result.SplitSensorsEnabled);
        result.Row.Cells["Split2"].Value = FormatSplit(
            result.Split2Us, result.Split2Unavailable, result.SplitSensorsEnabled);
        result.Row.Cells["TrapToFinish"].Value = FormatSegment(
            result.SpeedTrapUs, result.ElapsedUs, true);
        result.Row.Cells["Speed"].Value = result.SpeedMphX100.HasValue
            ? (result.SpeedMphX100.Value / 100.0).ToString("0.00", CultureInfo.CurrentCulture)
            : result.SpeedInvalid ? "Invalid" : result.SpeedUnavailable ? "N/A" : "";
        result.Row.Cells["Place"].Value = result.Place?.ToString(CultureInfo.CurrentCulture) ?? "";

        var outcome = result.Fouled ? "Red light" :
            result.BreakoutUs.HasValue ? $"Breakout by {FormatSeconds(result.BreakoutUs)}" :
            result.DidNotFinish ? "DNF" :
            result.Winner ? "Winner" :
            result.Place.HasValue ? $"Place {result.Place}" :
            result.Valid ? "Valid" :
            result.Complete ? "No result" :
            result.ReactionUs.HasValue ? "Running" : "Armed";
        result.Row.Cells["Outcome"].Value = outcome;

        result.Row.DefaultCellStyle.BackColor = result.Fouled || result.DidNotFinish
            ? Color.FromArgb(252, 230, 230)
            : result.BreakoutUs.HasValue
                ? Color.FromArgb(255, 244, 214)
                : result.Complete && (result.Valid || result.Place.HasValue || result.Winner)
                    ? Color.FromArgb(218, 242, 225)
                    : SystemColors.Window;
    }

    private static string FormatSeconds(long? microseconds) => microseconds.HasValue
        ? (microseconds.Value / 1_000_000.0).ToString("0.000", CultureInfo.CurrentCulture)
        : "";

    private static string FormatSplit(long? value, bool unavailable, bool enabled) =>
        value.HasValue ? FormatSeconds(value) : unavailable ? "Missed" : enabled ? "" : "N/A";

    private static string FormatSegment(long? start, long? end, bool enabled) =>
        start.HasValue && end.HasValue && end >= start
            ? FormatSeconds(end - start)
            : enabled ? "" : "N/A";

    private void MarkIncompleteRows()
    {
        foreach (var result in currentResults.Values.Where(result => !result.Complete && !passInterrupted))
        {
            result.Row.Cells["Outcome"].Value = "Incomplete";
            result.Row.DefaultCellStyle.BackColor = Color.FromArgb(245, 246, 247);
        }
    }

    private void ClearFinish()
    {
        finishForm?.Close();
        finishResult = null;
        finishButton.Enabled = false;
    }

    private void ClearResults()
    {
        ClearFinish();
        currentResults.Clear();
        resultsGrid.Rows.Clear();
        resultsGrid.Columns["Split1"]!.Visible = false;
        resultsGrid.Columns["Split2"]!.Visible = false;
        passNumber = 0;
        startTreeButton.Visible = false;
        startTreeButton.Enabled = false;
        sessionSummary.Text = "No passes armed";
    }

    private void ShowFinish()
    {
        if (finishResult is null) return;
        if (finishForm is null || finishForm.IsDisposed)
            finishForm = new PassFinishForm(finishResult);
        if (!finishForm.Visible) finishForm.Show(this);
        finishForm.BringToFront();
    }

    private sealed class PassLaneResult(DataGridViewRow row)
    {
        public DataGridViewRow Row { get; } = row;
        public long? ReactionUs { get; set; }
        public long? ElapsedUs { get; set; }
        public long? SpeedMphX100 { get; set; }
        public bool SplitSensorsEnabled { get; set; }
        public long? Split1Us { get; set; }
        public long? Split2Us { get; set; }
        public long? SpeedTrapUs { get; set; }
        public bool Split1Unavailable { get; set; }
        public bool Split2Unavailable { get; set; }
        public long? BreakoutUs { get; set; }
        public int? Place { get; set; }
        public bool Fouled { get; set; }
        public bool Valid { get; set; }
        public bool DidNotFinish { get; set; }
        public bool ElapsedUnavailable { get; set; }
        public bool SpeedUnavailable { get; set; }
        public bool SpeedInvalid { get; set; }
        public bool Winner { get; set; }
        public bool Complete { get; set; }
    }
}
