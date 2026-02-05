using System.Collections.Concurrent;
using System.Diagnostics;
using System.Net.Sockets;
using Google.Protobuf;
using LoadTest.Proto;

sealed class VirtualClient : IDisposable
{
    const int HeaderSize = 4;
    const int ResponseTimeoutMs = 10_000;

    // 패킷 ID 상수 (서버와 동일)
    const ushort PKT_C_LOGIN = 1, PKT_S_LOGIN = 2;
    const ushort PKT_C_REGISTER = 3, PKT_S_REGISTER = 4;
    const ushort PKT_C_ENTER_GAME = 5, PKT_S_PLAYER_INFO = 6;
    const ushort PKT_C_CHAT = 8;
    const ushort PKT_C_UPGRADE_HARDWARE = 11, PKT_S_UPGRADE_HARDWARE = 12;
    const ushort PKT_C_MANUAL_CLICK = 151, PKT_S_MANUAL_CLICK = 152;
    const ushort PKT_C_LEADERBOARD = 160, PKT_S_LEADERBOARD = 161;
    const ushort PKT_S_ERROR = 101;

    readonly string _host;
    readonly int _port;
    readonly int _index;
    readonly MetricsCollector _metrics;
    readonly CancellationToken _ct;
    readonly ConcurrentDictionary<ushort, TaskCompletionSource<byte[]>> _pending = new();

    TcpClient? _tcp;
    NetworkStream? _stream;
    ulong _playerUid;
    volatile bool _connected;

    public VirtualClient(string host, int port, int index, MetricsCollector metrics, CancellationToken ct)
    {
        _host = host;
        _port = port;
        _index = index;
        _metrics = metrics;
        _ct = ct;
    }

    public async Task RunAsync()
    {
        bool connectSucceeded = false;
        try
        {
            // 1. TCP 연결
            _tcp = new TcpClient { NoDelay = true };
            await _tcp.ConnectAsync(_host, _port, _ct);
            _stream = _tcp.GetStream();
            _connected = true;
            connectSucceeded = true;
            _metrics.RecordConnection(true);

            // 수신 루프 시작
            _ = Task.Run(ReceiveLoop, _ct);

            var deviceId = $"LOAD_{_index:D6}";
            var nickname = $"Bot_{_index:D4}";

            // 2. 회원가입 (이미 가입된 경우 실패해도 무관, 3초 timeout)
            var regTcs = new TaskCompletionSource<byte[]>(TaskCreationOptions.RunContinuationsAsynchronously);
            _pending[PKT_S_REGISTER] = regTcs;
            await SendPacketAsync(new C_Register { AuthType = "DEVICE", AuthKey = deviceId, Nickname = nickname }, PKT_C_REGISTER);
            _metrics.RecordPacketSent();
            try
            {
                using var regCts = CancellationTokenSource.CreateLinkedTokenSource(_ct);
                regCts.CancelAfter(3000);
                await regTcs.Task.WaitAsync(regCts.Token);
            }
            catch { }
            finally { _pending.TryRemove(PKT_S_REGISTER, out _); }

            // 3. 로그인
            var loginBody = await SendAndWaitAsync(
                new C_Login { AuthType = "DEVICE", AuthKey = deviceId, ClientVersion = "1.0.0" },
                PKT_C_LOGIN, PKT_S_LOGIN, "Login");

            if (loginBody != null)
            {
                var resp = S_Login.Parser.ParseFrom(loginBody);
                if (!resp.Success)
                {
                    _metrics.RecordError($"Login failed: {resp.Message}");
                    return;
                }
                _playerUid = resp.PlayerUid;
            }
            else return;

            // 4. 게임 진입
            await SendAndWaitAsync(
                new C_EnterGame { PlayerUid = _playerUid },
                PKT_C_ENTER_GAME, PKT_S_PLAYER_INFO, "EnterGame");

            // 5. 액션 루프
            var rng = new Random(_index);
            while (!_ct.IsCancellationRequested)
            {
                int roll = rng.Next(100);

                if (roll < 40)
                {
                    // 채팅 (40%) - fire & forget (브로드캐스트이므로 응답 매칭 불필요)
                    await SendFireAndForget(
                        new C_Chat { Message = $"test_{rng.Next(9999)}", Type = ChatType.Normal },
                        PKT_C_CHAT);
                }
                else if (roll < 70)
                {
                    // 수동 클릭 (30%)
                    await SendAndWaitAsync(
                        new C_ManualClick { ClickCount = rng.Next(1, 50) },
                        PKT_C_MANUAL_CLICK, PKT_S_MANUAL_CLICK, "ManualClick");
                }
                else if (roll < 85)
                {
                    // 하드웨어 업그레이드 (15%)
                    await SendAndWaitAsync(
                        new C_UpgradeHardware { HardwareType = rng.Next(1, 4) },
                        PKT_C_UPGRADE_HARDWARE, PKT_S_UPGRADE_HARDWARE, "Upgrade");
                }
                else
                {
                    // 리더보드 조회 (15%)
                    await SendAndWaitAsync(
                        new C_Leaderboard { Type = rng.Next(1, 4) },
                        PKT_C_LEADERBOARD, PKT_S_LEADERBOARD, "Leaderboard");
                }

                // 랜덤 딜레이 0.5~2초
                await Task.Delay(rng.Next(500, 2001), _ct);
            }
        }
        catch (OperationCanceledException) { }
        catch (Exception ex)
        {
            if (!connectSucceeded)
                _metrics.RecordConnection(false);
            var errMsg = $"Client[{_index}] {ex.GetType().Name}: {ex.Message}";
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

    async Task<byte[]?> SendAndWaitAsync(IMessage msg, ushort sendId, ushort expectId, string action)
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
            var errMsg = $"Client[{_index}] {action} timeout";
            _metrics.RecordError(errMsg);
            Console.WriteLine($"\n[TIMEOUT] {errMsg}");
            return null;
        }
        finally
        {
            _pending.TryRemove(expectId, out _);
        }
    }

    async Task SendFireAndForget(IMessage msg, ushort sendId)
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

                // S_ERROR는 대기 중인 첫 번째 TCS에 전달
                if (id == PKT_S_ERROR)
                {
                    foreach (var kvp in _pending)
                    {
                        if (_pending.TryRemove(kvp.Key, out var errorTcs))
                        {
                            errorTcs.TrySetResult(Array.Empty<byte>());
                            Console.WriteLine($"\n[S_ERROR] Client[{_index}] received server error");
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
            // 대기 중인 TCS 모두 취소
            foreach (var kvp in _pending)
                kvp.Value.TrySetCanceled();
            _pending.Clear();
        }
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
