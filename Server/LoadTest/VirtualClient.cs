using System.Collections.Concurrent;
using System.Diagnostics;
using System.Net.Sockets;
using Google.Protobuf;
using GameClient.Network.Gen;

sealed class VirtualClient : IDisposable
{
    const int HeaderSize = 4;
    const int ResponseTimeoutMs = 10_000;

    // 패킷 ID 상수 (서버와 동일)
    public const ushort PKT_C_LOGIN = 1, PKT_S_LOGIN = 2;
    public const ushort PKT_C_REGISTER = 3, PKT_S_REGISTER = 4;
    public const ushort PKT_C_ENTER_GAME = 5, PKT_S_PLAYER_INFO = 6;
    public const ushort PKT_C_CHAT = 8;
    public const ushort PKT_C_UPGRADE_HARDWARE = 11, PKT_S_UPGRADE_HARDWARE = 12;
    public const ushort PKT_C_MANUAL_CLICK = 151, PKT_S_MANUAL_CLICK = 152;
    public const ushort PKT_C_LEADERBOARD = 160, PKT_S_LEADERBOARD = 161;
    public const ushort PKT_S_ERROR = 101;
    public const ushort PKT_C_ENTER_MEGACORP = 120, PKT_S_ENTER_MEGACORP = 121;
    public const ushort PKT_C_CLEAR_MEGACORP = 122, PKT_S_CLEAR_MEGACORP = 123;
    public const ushort PKT_C_MEGACORP_INFO = 124, PKT_S_MEGACORP_INFO = 125;
    public const ushort PKT_C_FAIL_MEGACORP = 126, PKT_S_FAIL_MEGACORP = 127;
    public const ushort PKT_C_TOOL_LIST = 80, PKT_S_TOOL_LIST = 81;
    public const ushort PKT_C_DAILY_DUNGEON_INFO = 102, PKT_S_DAILY_DUNGEON_INFO = 103;
    public const ushort PKT_C_ENTER_DAILY_DUNGEON = 104, PKT_S_ENTER_DAILY_DUNGEON = 105;
    public const ushort PKT_C_CLEAR_DAILY_DUNGEON = 106, PKT_S_CLEAR_DAILY_DUNGEON = 107;
    public const ushort PKT_C_WORLD_EVENT_INFO = 110, PKT_S_WORLD_EVENT_INFO = 111;
    public const ushort PKT_C_ACHIEVEMENT_LIST = 130, PKT_S_ACHIEVEMENT_LIST = 131;
    public const ushort PKT_C_CREW_DONATE = 64, PKT_S_CREW_DONATE = 65;

    readonly string _host;
    readonly int _port;
    readonly MetricsCollector _metrics;
    readonly CancellationToken _ct;
    readonly IScenario _scenario;
    readonly ConcurrentDictionary<ushort, TaskCompletionSource<byte[]>> _pending = new();

    TcpClient? _tcp;
    NetworkStream? _stream;
    volatile bool _connected;

    public int Index { get; }
    public ulong PlayerUid { get; private set; }

    public VirtualClient(string host, int port, int index, MetricsCollector metrics, CancellationToken ct, IScenario scenario)
    {
        _host = host;
        _port = port;
        Index = index;
        _metrics = metrics;
        _ct = ct;
        _scenario = scenario;
    }

    public async Task<byte[]?> SendAndWaitAsync(IMessage msg, ushort sendId, ushort expectId, string action)
    {
        var tcs = new TaskCompletionSource<byte[]>(TaskCreationOptions.RunContinuationsAsynchronously);
        _pending[expectId] = tcs;

        var sw = Stopwatch.StartNew();
        await SendPacketAsync(msg, sendId);
        _metrics.RecordPacketSent();

        try
        {
            using var cts = CancellationTokenSource.CreateLinkedTokenSource(_ct);
            cts.CancelAfter(ResponseTimeoutMs);
            var result = await tcs.Task.WaitAsync(cts.Token);
            sw.Stop();
            _metrics.RecordResponseTime(action, sw.Elapsed.TotalMilliseconds);
            return result;
        }
        catch (OperationCanceledException) when (!_ct.IsCancellationRequested)
        {
            var errMsg = $"Client[{Index}] {action} timeout";
            _metrics.RecordError(errMsg);
            Console.WriteLine($"\n[TIMEOUT] {errMsg}");
            return null;
        }
        finally
        {
            _pending.TryRemove(expectId, out _);
        }
    }

    public async Task SendFireAndForget(IMessage msg, ushort sendId)
    {
        await SendPacketAsync(msg, sendId);
        _metrics.RecordPacketSent();
    }

    async Task SendPacketAsync(IMessage msg, ushort packetId)
    {
        if (!_connected || _stream == null) return;

        byte[] body = msg.ToByteArray();
        ushort totalSize = (ushort)(HeaderSize + body.Length);
        byte[] packet = new byte[totalSize];
        BitConverter.TryWriteBytes(packet.AsSpan(0, 2), totalSize);
        BitConverter.TryWriteBytes(packet.AsSpan(2, 2), packetId);
        body.CopyTo(packet, HeaderSize);

        await _stream.WriteAsync(packet, _ct);
    }

    async Task ReceiveLoop()
    {
        byte[] header = new byte[HeaderSize];
        try
        {
            while (_connected && !_ct.IsCancellationRequested)
            {
                if (!await ReadExactAsync(header, HeaderSize)) break;

                ushort size = BitConverter.ToUInt16(header, 0);
                ushort id = BitConverter.ToUInt16(header, 2);

                if (size < HeaderSize) break;

                int bodyLen = size - HeaderSize;
                byte[] body = bodyLen > 0 ? new byte[bodyLen] : Array.Empty<byte>();
                if (bodyLen > 0 && !await ReadExactAsync(body, bodyLen)) break;

                _metrics.RecordPacketReceived();

                if (id == PKT_S_ERROR)
                {
                    foreach (var kvp in _pending)
                    {
                        if (_pending.TryRemove(kvp.Key, out var errorTcs))
                        {
                            errorTcs.TrySetResult(Array.Empty<byte>());
                            Console.WriteLine($"\n[S_ERROR] Client[{Index}] received server error");
                            break;
                        }
                    }
                }
                else if (_pending.TryRemove(id, out var tcs))
                    tcs.TrySetResult(body);
            }
        }
        catch (Exception) when (_ct.IsCancellationRequested) { }
        catch (Exception) { }
        finally
        {
            _connected = false;
            foreach (var kvp in _pending)
                kvp.Value.TrySetCanceled();
            _pending.Clear();
        }
    }

    public async Task RunAsync()
    {
        bool connectSucceeded = false;
        try
        {
            _tcp = new TcpClient { NoDelay = true };
            await _tcp.ConnectAsync(_host, _port, _ct);
            _stream = _tcp.GetStream();
            _connected = true;
            connectSucceeded = true;
            _metrics.RecordConnection(true);

            _ = Task.Run(ReceiveLoop, _ct);

            var deviceId = $"LOAD_{Index:D6}";
            var nickname = $"Bot_{Index:D4}";

            // 1. 로그인 시도
            byte[]? loginBody = await SendAndWaitAsync(
                new C_Login { AuthType = "DEVICE", AuthKey = deviceId, ClientVersion = "1.0.0" },
                PKT_C_LOGIN, PKT_S_LOGIN, "Login");

            if (loginBody != null)
            {
                var resp = S_Login.Parser.ParseFrom(loginBody);
                if (resp.Success)
                {
                    PlayerUid = resp.PlayerUid;
                }
                else
                {
                    // 2. 로그인 실패 → 회원가입 후 재로그인
                    await SetupSendAndWaitAsync(
                        new C_Register { AuthType = "DEVICE", AuthKey = deviceId, Nickname = nickname },
                        PKT_C_REGISTER, PKT_S_REGISTER);

                    loginBody = await SetupSendAndWaitAsync(
                        new C_Login { AuthType = "DEVICE", AuthKey = deviceId, ClientVersion = "1.0.0" },
                        PKT_C_LOGIN, PKT_S_LOGIN);

                    if (loginBody != null)
                    {
                        var resp2 = S_Login.Parser.ParseFrom(loginBody);
                        if (!resp2.Success) return;
                        PlayerUid = resp2.PlayerUid;
                    }
                    else return;
                }
            }
            else return;

            // 시나리오 실행
            await _scenario.RunAsync(this, _ct);
        }
        catch (OperationCanceledException) { }
        catch (Exception ex)
        {
            if (!connectSucceeded)
                _metrics.RecordConnection(false);
            var errMsg = $"Client[{Index}] {ex.GetType().Name}: {ex.Message}";
            _metrics.RecordError(errMsg);
            Console.WriteLine($"\n[ERROR] {errMsg}");
        }
        finally
        {
            if (connectSucceeded && _connected)
                _metrics.RecordDisconnect();
            _connected = false;
            Dispose();
        }
    }

    async Task<byte[]?> SetupSendAndWaitAsync(IMessage msg, ushort sendId, ushort expectId)
    {
        var tcs = new TaskCompletionSource<byte[]>(TaskCreationOptions.RunContinuationsAsynchronously);
        _pending[expectId] = tcs;
        await SendPacketAsync(msg, sendId);
        _metrics.RecordPacketSent();
        try
        {
            using var cts = CancellationTokenSource.CreateLinkedTokenSource(_ct);
            cts.CancelAfter(ResponseTimeoutMs);
            return await tcs.Task.WaitAsync(cts.Token);
        }
        catch { return null; }
        finally { _pending.TryRemove(expectId, out _); }
    }

    async Task<bool> ReadExactAsync(byte[] buf, int count)
    {
        int read = 0;
        while (read < count)
        {
            int n = await _stream!.ReadAsync(buf.AsMemory(read, count - read), _ct);
            if (n == 0) return false;
            read += n;
        }
        return true;
    }

    public void Dispose()
    {
        _stream?.Dispose();
        _tcp?.Dispose();
    }
}
