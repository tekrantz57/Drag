using System.Reflection;
using System.Drawing;
using System.Windows.Forms;
using DragWin;

internal static class PracticeUiTests
{
    public static void Run()
    {
        Exception? failure = null;
        var thread = new Thread(() => { try { Test(); } catch (Exception e) { failure = e; } });
        thread.SetApartmentState(ApartmentState.STA);
        thread.Start();
        thread.Join();
        if (failure is not null) throw new Exception("Practice UI test failed", failure);
        Console.WriteLine("Practice dial and interval display tests passed.");
    }

    private static void Test()
    {
        const BindingFlags flags = BindingFlags.Instance | BindingFlags.NonPublic;
        var root = Path.Combine(Path.GetTempPath(), "drag-practice-ui-" + Guid.NewGuid());
        try
        {
            var repository = new RaceRepository(Path.Combine(root, "test.db"), Path.Combine(root, "backups"));
            var middle = new LaneLayout(2, 6);
            using (var selector = new ComboBox())
            {
                middle.Populate(selector);
                Check(selector.Items.Count == 7 && middle.Equals(selector.SelectedItem), "Pair selection was not restored.");
            }
            Check(TreeOutput.Problem(true, new ControllerIdentity("DRAG_MC_DUE", "0.1.8", 13, "SAM3X8E"), [3], middle) is null &&
                TreeOutput.Problem(false, new ControllerIdentity("DRAG_MC", "0.6.14", 13, "MEGA2560"), [2, 3], middle) is not null,
                "Custom pair firmware guard failed.");
            using (var pairForm = new MainForm(true, repository, new AppSettings
            {
                LaneCount = 2,
                LanePairMask = 6,
                PracticeLanes = [2, 3],
                VoiceAnnouncementsEnabled = false
            }))
            {
                var inputs = (CheckBox[])typeof(MainForm).GetField("practiceLaneChecks", flags)!.GetValue(pairForm)!;
                Check(inputs.Select(i => i.Enabled && i.Checked).SequenceEqual([false, true, true, false]), "Middle practice pair was lost.");
                object?[] pairArgs = [null, true, null];
                Check((bool)typeof(MainForm).GetMethod("TryBuildRaceSettingsCommands", flags)!.Invoke(pairForm, pairArgs)!, "Middle setup failed.");
                var setup = (List<string[]>)pairArgs[0]!;
                Check(setup.Any(c => c.SequenceEqual(new[] { "SET", "LANES", "2", "2,3" })) &&
                    setup.Where(c => c[1] == "DIAL").Select(c => c[2]).SequenceEqual(["2", "3"]), "Wrong middle lane commands.");
            }
            var settings = new AppSettings
            {
                RaceMode = "BRACKET",
                PracticeLanes = [1],
                DialSeconds = [1.234M, 2M, 3M, 4M],
                VoiceAnnouncementsEnabled = false
            };
            using var main = new MainForm(true, repository, settings);
            main.StartPosition = FormStartPosition.Manual;
            main.Location = new Point(-2500, 0);
            main.Show();
            var defaults = (NumericUpDown[])typeof(MainForm).GetField("dialInputs", flags)!.GetValue(main)!;
            var overrides = (NumericUpDown[])typeof(MainForm).GetField("practiceDialInputs", flags)!.GetValue(main)!;
            Check(overrides[0].Value == 1.234M, "Practice default not initialized.");
            var modes = (ComboBox)typeof(MainForm).GetField("modeSelector", flags)!.GetValue(main)!;
            modes.SelectedItem = "HEADS_UP";
            Check(!overrides[0].Enabled, "Heads-up enabled practice dial editing.");
            modes.SelectedItem = "BRACKET";
            Check(overrides[0].Enabled && !overrides[1].Enabled, "Dial controls did not follow selected lanes.");
            overrides[0].Value = 1.111M;
            var snapshot = (Dictionary<int, int>)typeof(MainForm).GetMethod("PracticeDials", flags)!
                .Invoke(main, [new[] { 1 }])!;
            object?[] args = [null, true, snapshot];
            Check((bool)typeof(MainForm).GetMethod("TryBuildRaceSettingsCommands", flags)!.Invoke(main, args)!, "Could not build commands.");
            var commands = (List<string[]>)args[0]!;
            Check(commands.Any(c => c.SequenceEqual(new[] { "SET", "DIAL", "1", "1111" })), "Override was not sent.");
            var lanes = (ComboBox)typeof(MainForm).GetField("laneCountSelector", flags)!.GetValue(main)!;
            lanes.SelectedItem = "2";
            overrides[3].Value = 4.321M;
            var twoLaneDials = (Dictionary<int, int>)typeof(MainForm).GetMethod("PracticeDials", flags)!
                .Invoke(main, [new[] { 1, 4 }])!;
            object?[] twoLaneArgs = [null, true, twoLaneDials];
            Check((bool)typeof(MainForm).GetMethod("TryBuildRaceSettingsCommands", flags)!.Invoke(main, twoLaneArgs)!, "Two-lane commands failed.");
            var twoCommands = (List<string[]>)twoLaneArgs[0]!;
            Check(twoCommands.Any(c => c.SequenceEqual(new[] { "SET", "DIAL", "4", "4321" })) &&
                !twoCommands.Any(c => c.Length > 2 && c[0] == "SET" && c[1] == "DIAL" && c[2] == "2"),
                "Two-lane dial assignment used an inactive lane.");
            lanes.SelectedItem = "4";
            Check(defaults[0].Value == 1.234M, "Override changed saved default.");
            typeof(MainForm).GetMethod("HandleMessage", flags)!.Invoke(main,
                [ProtocolMessage.Create("STATUS", "LANE", "1", "DIAL_MS", "1111")]);
            Check(defaults[0].Value == 1.234M, "Controller status overwrote default.");
            typeof(MainForm).GetMethod("ResetPracticeDials", flags)!.Invoke(main, null);
            Check(overrides[0].Value == 1.234M && snapshot[1] == 1111, "Next pass default or prior snapshot was changed.");
            overrides[0].Value = 1.222M;
            typeof(MainForm).GetMethod("DemoPracticeRun", flags)!.Invoke(main, null);
            var activeResults = (PassResultsForm)typeof(MainForm).GetField("passResultsForm", flags)!.GetValue(main)!;
            var actualDials = (IReadOnlyDictionary<int, int>)typeof(PassResultsForm).GetField("passDials", flags)!.GetValue(activeResults)!;
            Check(actualDials[1] == 1222 && overrides[0].Value == 1.222M && defaults[0].Value == 1.234M,
                "Demo lost the session dial or changed the saved default.");
            var nextDials = (Dictionary<int, int>)typeof(MainForm).GetMethod("PracticeDials", flags)!
                .Invoke(main, [new[] { 1 }])!;
            Check(nextDials[1] == 1222, "The next practice pass did not inherit the dial.");
            overrides[0].Value = 1.333M;
            Check(actualDials[1] == 1222, "Editing the next dial changed the armed pass.");
            var nextInputs = (NumericUpDown[])typeof(PassResultsForm).GetField("nextDials", flags)!.GetValue(activeResults)!;
            var nextButton = (Button)typeof(PassResultsForm).GetField("armNextButton", flags)!.GetValue(activeResults)!;
            Check(nextInputs[0].Value == 1.333M && nextInputs[0].Enabled && !nextInputs[1].Visible,
                "Practice window did not follow the main lane selection and dials.");
            nextInputs[0].Value = 1.444M;
            Check(overrides[0].Value == 1.444M && defaults[0].Value == 1.234M && actualDials[1] == 1222,
                "Inner editing changed a default or the prior result.");
            nextButton.PerformClick();
            var repeated = (IReadOnlyDictionary<int, int>)typeof(PassResultsForm).GetField("passDials", flags)!.GetValue(activeResults)!;
            Check(repeated[1] == 1444 && nextButton.Enabled && nextButton.Text.Contains("Demo"),
                "Rearming a demo did not use the new dial or remain simulated.");
            activeResults.BeginPass([1], [], dialMilliseconds: repeated, awaitingArm: true);
            Check(!overrides[0].Enabled && !nextInputs[0].Enabled && !nextButton.Enabled,
                "An active pass allowed editing or duplicate arming.");
            activeResults.SetupFailed("Test interruption");
            Check(overrides[0].Enabled && nextInputs[0].Enabled && !nextButton.Enabled &&
                ((Button)typeof(PassResultsForm).GetField("finishButton", flags)!.GetValue(activeResults)!).Enabled,
                "Failed setup lost the prior finish or enabled disconnected arming.");
            activeResults.Close();
            using (var multiClient = new DragSerialClient())
            using (var multi = new PassResultsForm(multiClient, false, "", SpeechBackendMode.Automatic))
            {
                multi.Size = multi.MinimumSize;
                multi.Show();
                var boxes = (NumericUpDown[])typeof(PassResultsForm).GetField("nextDials", flags)!.GetValue(multi)!;
                multi.UpdatePracticeControls(twoLaneDials, true, true, false);
                Check(boxes[0].Visible && boxes[3].Visible && !boxes[1].Visible && !boxes[2].Visible &&
                    boxes[3].Value == 4.321M, "Outer lanes must have separate practice dial-ins.");
                var all = new Dictionary<int, int> { [1] = 1000, [2] = 2000, [3] = 3000, [4] = 4000 };
                multi.UpdatePracticeControls(all, true, true, false);
                Application.DoEvents();
                var bar = (FlowLayoutPanel)typeof(PassResultsForm).GetField("practiceBar", flags)!.GetValue(multi)!;
                Check(boxes.All(b => b.Visible && b.Enabled && bar.ClientRectangle.Contains(b.Parent!.Bounds)) &&
                    boxes.Select(b => b.Parent!.Left).Distinct().Count() == 4, "Four dial-ins must fit side by side.");
                multi.BeginPass([1, 4], []);
                multi.ProcessMessages([ProtocolMessage.Create("ERROR", "SENSOR_CAPTURE_NOISE", "LANE", "4", "SENSOR", "STAGE")]);
                var warning = (Label)typeof(PassResultsForm).GetField("sessionSummary", flags)!.GetValue(multi)!;
                Check(!multi.PassActive && warning.Text.Contains("Lane 4 STAGE") && warning.Text.Contains("Reset Counts"),
                    "Capture warning did not identify the sensor and recovery step.");
            }
            main.Size = new Size(900, 430);
            Application.DoEvents();
            var arm = (Button)typeof(MainForm).GetField("startPracticeButton", flags)!.GetValue(main)!;
            var armBounds = new Rectangle(main.PointToClient(arm.PointToScreen(Point.Empty)), arm.Size);
            Check(main.ClientRectangle.Contains(armBounds), "Practice controls clipped at compact window size.");
            var screenshot = Environment.GetEnvironmentVariable("DRAG_PRACTICE_SCREENSHOT");
            if (!string.IsNullOrEmpty(screenshot))
            {
                using var bitmap = new Bitmap(main.Width, main.Height);
                main.DrawToBitmap(bitmap, new Rectangle(Point.Empty, main.Size));
                bitmap.Save(screenshot);
            }

            using var client = new DragSerialClient();
            using var form = new PassResultsForm(client, false, "", SpeechBackendMode.Automatic);
            var grid = (DataGridView)typeof(PassResultsForm).GetField("resultsGrid", flags)!.GetValue(form)!;
            form.BeginPass([1], [], false, snapshot);
            Check(!grid.Columns["Split1"]!.Visible && !grid.Columns["Split2"]!.Visible, "Uninstalled intervals visible.");
            Check(!grid.Columns.Contains("Split1To2") && !grid.Columns.Contains("Split2ToTrap"), "Extra segment columns remain.");
            form.BeginPass([1, 2], [1], false, snapshot);
            Check(grid.Columns["Split1"]!.Visible && grid.Columns["Split2"]!.Visible, "Installed intervals hidden.");
            Check(grid.Rows[2].Cells["Split1"].Value?.ToString() == "N/A", "Uninstalled lane not marked unavailable.");
            typeof(PassResultsForm).GetMethod("ClearResults", flags)!.Invoke(form, null);
            Check(!grid.Columns["Split1"]!.Visible, "Clear retained empty interval columns.");
        }
        finally { if (Directory.Exists(root)) Directory.Delete(root, true); }
    }

    private static void Check(bool ok, string message) { if (!ok) throw new Exception(message); }
}
