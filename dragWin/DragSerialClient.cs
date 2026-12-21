using System.IO.Ports;

namespace DragWin;

public sealed class DragSerialClient : IDisposable
{
    private readonly object syncRoot = new();
    private readonly object receiveSyncRoot = new();
    private readonly SerialLog log = new();
    private SerialPort? serialPort;
    private SerialReceiveQueue? receiveQueue;
    private string? lastTreeEventSignature;
    private long lastTreeEventAtMs;
    private ControllerIdentity? currentControllerIdentity;
    private uint? lastRaceSequence;
    private int connectionGeneration;
    private readonly SemaphoreSlim raceSetupLock = new(1, 1);

    public int ConnectionGeneration => Volatile.Read(ref connectionGeneration);
    internal int? LevelShiftConfirmedGeneration { get; set; }
    internal static bool SupportsRaceSetup(ControllerIdentity? identity) =>
        StarterButtonSession.Supported(identity) && identity!.ProtocolVersion is 12 or 13;
    internal const string RaceSetupRequirement =
        "Race setup requires DragMC protocol 12 or 13. Check the controller firmware and DragWin versions.";

    public event EventHandler<ProtocolMessage>? MessageReceived;
    public event EventHandler<string>? ProtocolError;

    public string LogPath => log.Path;

    public DateTimeOffset? LastFrameReceivedAt { get; private set; }

    public DateTimeOffset? LastHelloReceivedAt { get; private set; }

    public DateTimeOffset? LastHeartbeatReceivedAt { get; private set; }

    public ControllerIdentity? CurrentControllerIdentity =>
        Volatile.Read(ref currentControllerIdentity);

    public bool IsConnected
    {
        get
        {
            lock (syncRoot)
            {
                return serialPort?.IsOpen == true;
            }
        }
    }

    public static string[] GetPortNames() =>
        SerialPort.GetPortNames()
            .OrderBy(port => port, StringComparer.OrdinalIgnoreCase)
            .ToArray();

    public void Connect(string portName, int baudRate = 115200)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(portName);

        lock (syncRoot)
        {
            DisconnectCore();

            var port = new SerialPort(portName, baudRate)
            {
                NewLine = "\n",
                ReadTimeout = 1000,
                WriteTimeout = 1000,
                // Opening a Mega serial port with DTR asserted can reset it.
                DtrEnable = false,
                RtsEnable = false
            };

            try
            {
                port.Open();
                port.DiscardInBuffer();
                LastFrameReceivedAt = null;
                LastHelloReceivedAt = null;
                LastHeartbeatReceivedAt = null;
                Volatile.Write(ref currentControllerIdentity, null);
                lastTreeEventSignature = null;
                lastTreeEventAtMs = 0;
                serialPort = port;
                receiveQueue = new SerialReceiveQueue(
                    line => { if (ReferenceEquals(Volatile.Read(ref serialPort), port)) ProcessReceivedLine(line); },
                    error => { if (ReferenceEquals(Volatile.Read(ref serialPort), port)) ReportReceiveError(error); });
                port.DataReceived += SerialPortOnDataReceived;
                log.Info($"serial port open on {portName} at {baudRate} baud");
            }
            catch (Exception exception)
            {
                port.Dispose();
                log.Error(exception, $"serial open failed on {portName}");
                throw;
            }
        }
    }

    public void Disconnect()
    {
        lock (syncRoot)
        {
            DisconnectCore();
        }
    }

    public void Send(params string[] parts) => SendCore(parts, duringSetup: false);

    private static bool ChangesRaceSetup(string[] command) =>
        command.Length > 0 && command[0] is "SET" or "SETUP" or "ARM" or "RESET" or "START_TREE" or "LIGHT_TEST";

    private void SendCore(string[] parts, bool duringSetup)
    {
        var line = ProtocolMessage.Create(parts).Encode();

        lock (syncRoot)
        {
            if (!duringSetup && raceSetupLock.CurrentCount == 0 && ChangesRaceSetup(parts))
                throw new InvalidOperationException("Race setup is already in progress.");
            if (serialPort?.IsOpen != true)
            {
                throw new InvalidOperationException("The serial port is not connected.");
            }

            try
            {
                serialPort.WriteLine(line);
                log.Info($"TX {line}");
            }
            catch (Exception exception) when (
                exception is IOException or InvalidOperationException or TimeoutException)
            {
                log.Error(exception, "serial write failed");
                throw;
            }
        }
    }

    public void SendBatch(IEnumerable<string[]> commands)
    {
        ArgumentNullException.ThrowIfNull(commands);
        var batch = commands.ToArray();
        var lines = batch
            .Select(parts => ProtocolMessage.Create(parts).Encode())
            .ToArray();
        if (lines.Length == 0)
        {
            return;
        }

        lock (syncRoot)
        {
            if (raceSetupLock.CurrentCount == 0 && batch.Any(ChangesRaceSetup))
                throw new InvalidOperationException("Race setup is already in progress.");
            if (serialPort?.IsOpen != true)
            {
                throw new InvalidOperationException("The serial port is not connected.");
            }

            try
            {
                serialPort.Write(string.Join(serialPort.NewLine, lines) + serialPort.NewLine);
                foreach (var line in lines)
                {
                    log.Info($"TX {line}");
                }
            }
            catch (Exception exception) when (
                exception is IOException or InvalidOperationException or TimeoutException)
            {
                log.Error(exception, "serial batch write failed");
                throw;
            }
        }
    }

    internal async Task ConfigureAndArmAsync(IEnumerable<string[]> commands, Action? beforeArm = null)
    {
        if (!await raceSetupLock.WaitAsync(0))
            throw new InvalidOperationException("Another race setup is already in progress.");
        var generation = ConnectionGeneration;
        var armSent = false;
        try
        {
            var identity = CurrentControllerIdentity;
            if (!SupportsRaceSetup(identity)) throw new InvalidOperationException(RaceSetupRequirement);
            foreach (var request in commands.Prepend(new[] { "SETUP", "BEGIN" }))
            {
                var command = SetupFrame(request, identity!.ProtocolVersion);
                var reply = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
                string[] expected = ["ACK", .. command];
                void OnReply(object? sender, ProtocolMessage message)
                {
                    if (message.Parts.SequenceEqual(expected)) reply.TrySetResult();
                    else if (message.Type == "ERROR")
                        reply.TrySetException(new InvalidOperationException(message.ErrorDescription()));
                }
                void OnError(object? sender, string error) =>
                    reply.TrySetException(new InvalidOperationException(error));
                MessageReceived += OnReply;
                ProtocolError += OnError;
                try
                {
                    lock (syncRoot)
                    {
                        if (generation != ConnectionGeneration)
                            throw new InvalidOperationException("The controller connection changed during setup.");
                        if (command[0] == "ARM") { beforeArm?.Invoke(); armSent = true; }
                        SendCore(command, duringSetup: true);
                    }
                    await reply.Task.WaitAsync(TimeSpan.FromSeconds(2)).ConfigureAwait(false);
                }
                finally
                {
                    MessageReceived -= OnReply;
                    ProtocolError -= OnError;
                }
            }
            if (generation != ConnectionGeneration)
                throw new InvalidOperationException("The controller connection changed during setup.");
        }
        catch (Exception exception) when (exception is IOException or InvalidOperationException or TimeoutException or UnauthorizedAccessException)
        {
            if (!armSent && generation == ConnectionGeneration && IsConnected)
            {
                var cancelled = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
                void OnCancel(object? sender, ProtocolMessage message)
                {
                    if (message.Parts.SequenceEqual(new[] { "ACK", "SETUP", "CANCEL" }))
                        cancelled.TrySetResult();
                }
                MessageReceived += OnCancel;
                try
                {
                    SendCore(["SETUP", "CANCEL"], duringSetup: true);
                    await cancelled.Task.WaitAsync(TimeSpan.FromSeconds(2)).ConfigureAwait(false);
                }
                catch (Exception cancelError) when (cancelError is IOException or InvalidOperationException or TimeoutException or UnauthorizedAccessException) { }
                finally { MessageReceived -= OnCancel; }
            }
            throw new InvalidOperationException(
                armSent
                    ? "ARM may have reached the controller. Check the controller and explicitly reset before retrying."
                    : "Setup was not confirmed. The controller may remain held; retry setup or explicitly reset.", exception);
        }
        finally { raceSetupLock.Release(); }
    }

    private void SerialPortOnDataReceived(object sender, SerialDataReceivedEventArgs e)
    {
        var port = (SerialPort)sender;

        try
        {
            lock (receiveSyncRoot)
            {
                if (!ReferenceEquals(Volatile.Read(ref serialPort), port)) return;
                var receivedText = port.ReadExisting();
                if (receivedText.Length != 0) receiveQueue?.Feed(receivedText);
            }
        }
        catch (Exception exception) when (
            exception is IOException or InvalidOperationException)
        {
            log.Error(exception, $"serial read failed on {port.PortName}");
            ProtocolError?.Invoke(this, exception.Message);
        }
    }

    private void ReportReceiveError(string error)
    {
        log.Warn(error);
        ProtocolError?.Invoke(this, error);
    }

    internal static string[] SetupFrame(string[] request, int protocol) =>
        protocol == 13 && request is ["SETUP", "BEGIN"] or ["ARM", "AUTO" or "MANUAL"]
            ? [.. request, "13"] : request;

    private void ProcessReceivedLine(string line)
    {
        if (line.Length == 0)
        {
            return;
        }

        log.Raw(line);
        if (ProtocolMessage.TryParse(line, out var message, out var error))
        {
            UpdateControllerPresence(message!);
            if (message!.Type is "EVENT" or "RESULT" &&
                message.Parts.Count >= 5 && message.Parts[^4] == "SEQ" &&
                uint.TryParse(message.Parts[^3], out var sequence))
            {
                if (lastRaceSequence is uint previous && sequence != unchecked(previous + 1))
                    ReportReceiveError($"Controller event/result sequence gap ({previous} to {sequence}).");
                lastRaceSequence = sequence;
            }
            if (!IsDuplicateTreeEvent(line, message!))
            {
                MessageReceived?.Invoke(this, message!);
            }
            return;
        }

        log.Warn($"rejected serial line '{line}': {error}");
        ProtocolError?.Invoke(this, $"{error} Raw line: {line}");
    }

    private void UpdateControllerPresence(ProtocolMessage message)
    {
        LastFrameReceivedAt = DateTimeOffset.Now;
        if (message.Type == "HELLO")
        {
            LastHelloReceivedAt = LastFrameReceivedAt;
            if (ControllerIdentity.TryParse(message, out var identity))
            {
                Volatile.Write(ref currentControllerIdentity, identity);
            }
        }
        else if (message.Type == "HEARTBEAT")
        {
            LastHeartbeatReceivedAt = LastFrameReceivedAt;
        }
    }

    private bool IsDuplicateTreeEvent(string line, ProtocolMessage message)
    {
        if (message.Parts.Count < 2 ||
            message.Type != "EVENT" ||
            message.Parts[1] != "TREE")
        {
            return false;
        }

        var signature = MessageSignatureWithoutMetadata(message);
        var nowMs = Environment.TickCount64;
        var duplicate =
            signature == lastTreeEventSignature &&
            nowMs - lastTreeEventAtMs <= 500;

        lastTreeEventSignature = signature;
        lastTreeEventAtMs = nowMs;
        return duplicate;
    }

    private static string MessageSignatureWithoutMetadata(ProtocolMessage message)
    {
        var metadataStart = message.Parts.Count;
        for (var index = 0; index < message.Parts.Count; index++)
        {
            if (message.Parts[index] is "SEQ" or "MS")
            {
                metadataStart = index;
                break;
            }
        }

        return string.Join(':', message.Parts.Take(metadataStart));
    }

    private void DisconnectCore()
    {
        if (serialPort is null)
        {
            return;
        }

        var port = serialPort;
        port.DataReceived -= SerialPortOnDataReceived;
        var portName = port.PortName;
        Volatile.Write(ref serialPort, null);
        Interlocked.Increment(ref connectionGeneration);
        receiveQueue?.Dispose();
        receiveQueue = null;
        if (port.IsOpen)
        {
            port.Close();
        }
        port.Dispose();
        LastFrameReceivedAt = null;
        LastHelloReceivedAt = null;
        LastHeartbeatReceivedAt = null;
        Volatile.Write(ref currentControllerIdentity, null);
        lastTreeEventSignature = null;
        lastRaceSequence = null;
        lastTreeEventAtMs = 0;
        log.Info($"serial port closed on {portName}");
    }

    public void Dispose()
    {
        Disconnect();
        GC.SuppressFinalize(this);
    }
}
