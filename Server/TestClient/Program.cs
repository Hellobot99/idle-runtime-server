using System;
using System.Net.Sockets;
using System.IO;
using System.Threading.Tasks;
using Google.Protobuf;
using GameClient.Network.Gen;

class Program
{
    const int HEADER_SIZE = 4;
    static TcpClient _client;
    static NetworkStream _stream;
    static bool _isConnected = false;
    
    // 테스트용 임시 디바이스 ID (랜덤 생성)
    static string _deviceId = "DEVICE_" + new Random().Next(1000, 9999);

    // [1] 패킷 ID 정의 (Protocol.proto와 반드시 일치해야 함)
    enum PacketId : ushort
    {
        PKT_NONE = 0,
        C_LOGIN = 1,
        S_LOGIN = 2,
        C_REGISTER = 3,     // 신규
        S_REGISTER = 4,     // 신규
        C_ENTER_GAME = 5,
        S_PLAYER_INFO = 6,
        C_CHAT = 7,         // 번호 변경됨
        S_CHAT = 8,         // 번호 변경됨
        S_NOTICE = 9,
        C_UPGRADE_HARDWARE = 10,
        S_UPGRADE_HARDWARE = 11,
        C_PING = 99,
        S_PONG = 100
    }

    static void Main(string[] args)
    {
        try
        {
            Console.WriteLine($"[Client] 내 디바이스 ID: {_deviceId}");
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");
            
            _client = new TcpClient("127.0.0.1", 7777);
            _stream = _client.GetStream();
            _isConnected = true;
            Console.WriteLine("[Client] Connected!");

            // 수신 스레드 시작
            Task.Run(() => ReceiveLoop());

            while (_isConnected)
            {
                Console.WriteLine("\n================ TEST MENU ================");
                Console.WriteLine($"[Current Device ID: {_deviceId}]");
                Console.WriteLine("[1] 회원가입 (C_REGISTER)");
                Console.WriteLine("[2] 로그인 (C_LOGIN)");
                Console.WriteLine("[3] 채팅 보내기 (C_CHAT)");
                Console.WriteLine("[Q] 종료");
                Console.Write("명령 선택: ");

                var key = Console.ReadKey(intercept: true).Key;
                Console.WriteLine();

                switch (key)
                {
                    case ConsoleKey.D1:
                        SendRegister();
                        break;
                    case ConsoleKey.D2:
                        SendLogin();
                        break;
                    case ConsoleKey.D3:
                        SendChat();
                        break;
                    case ConsoleKey.Q:
                        _isConnected = false;
                        _client.Close();
                        return;
                }
                
                System.Threading.Thread.Sleep(200); // 패킷 엉킴 방지용 대기
            }
        }
        catch (Exception e)
        {
            Console.WriteLine($"Error: {e.Message}");
        }
    }

    // --- [패킷 전송 함수들] ---

    // [회원가입 요청]
    static void SendRegister()
    {
        C_Register pkt = new C_Register
        {
            AuthType = "DEVICE",
            AuthKey = _deviceId,
            Nickname = "User_" + new Random().Next(100, 999) // 랜덤 닉네임
        };
        SendPacket(pkt, (ushort)PacketId.C_REGISTER);
        Console.WriteLine($"[Send] 회원가입 요청: {_deviceId} / {pkt.Nickname}");
    }

    // [로그인 요청]
    static void SendLogin()
    {
        C_Login pkt = new C_Login
        {
            AuthType = "DEVICE",
            AuthKey = _deviceId
        };
        SendPacket(pkt, (ushort)PacketId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청: {_deviceId}");
    }

    // [채팅 요청]
    static void SendChat()
    {
        Console.Write("보낼 메시지 입력: ");
        string msg = Console.ReadLine();

        if (string.IsNullOrEmpty(msg)) return;

        C_Chat pkt = new C_Chat
        {
            Message = msg,
            ChannelId = 1 // 1번 채널 가정
        };
        // 닉네임은 서버가 알아서 붙여주므로 안 보냄
        SendPacket(pkt, (ushort)PacketId.C_CHAT);
        Console.WriteLine($"[Send] 채팅 전송: {msg}");
    }

    static void SendPacket(IMessage packet, ushort packetId)
    {
        if (!_isConnected) return;

        byte[] bodyBytes = packet.ToByteArray();
        ushort size = (ushort)(HEADER_SIZE + bodyBytes.Length);

        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            // 리틀 엔디안 방식 (BitConverter) 주의
            // C++ 서버가 헤더를 어떻게 읽느냐에 따라 맞춰야 함 (여기선 정석대로 씀)
            bw.Write(size);     // 2 bytes
            bw.Write(packetId); // 2 bytes
            bw.Write(bodyBytes);

            byte[] sendBuffer = ms.ToArray();
            _stream.Write(sendBuffer, 0, sendBuffer.Length);
        }
    }

    // --- [패킷 수신 루프] ---
    static void ReceiveLoop()
    {
        byte[] headerBuffer = new byte[HEADER_SIZE];

        while (_isConnected)
        {
            try
            {
                // 1. 헤더 읽기 (4바이트)
                int totalRead = 0;
                while (totalRead < HEADER_SIZE)
                {
                    int read = _stream.Read(headerBuffer, totalRead, HEADER_SIZE - totalRead);
                    if (read == 0) throw new Exception("Disconnected");
                    totalRead += read;
                }

                ushort recvSize = BitConverter.ToUInt16(headerBuffer, 0);
                ushort recvId = BitConverter.ToUInt16(headerBuffer, 2);

                // 2. 바디 읽기
                int bodySize = recvSize - HEADER_SIZE;
                byte[] bodyBuffer = new byte[bodySize];
                
                totalRead = 0;
                while (totalRead < bodySize)
                {
                    int read = _stream.Read(bodyBuffer, totalRead, bodySize - totalRead);
                    if (read == 0) throw new Exception("Disconnected");
                    totalRead += read;
                }

                // 3. 패킷 ID별 처리
                switch ((PacketId)recvId)
                {
                    case PacketId.S_LOGIN:
                        {
                            S_Login res = S_Login.Parser.ParseFrom(bodyBuffer);
                            Console.WriteLine($"[Recv] 로그인 결과: {res.Success}, Msg: {res.Message}, UID: {res.PlayerUid}");
                            if (res.Success)
                            {
                                Console.WriteLine("   -> 게임 접속 및 데이터 로딩 시작 가능");
                            }
                        }
                        break;

                    case PacketId.S_REGISTER:
                        {
                            S_Register res = S_Register.Parser.ParseFrom(bodyBuffer);
                            Console.WriteLine($"[Recv] 회원가입 결과: {res.Success}, Msg: {res.Message}");
                        }
                        break;

                    case PacketId.S_CHAT:
                        {
                            S_Chat res = S_Chat.Parser.ParseFrom(bodyBuffer);
                            // 서버가 닉네임을 붙여서 보내줌
                            Console.WriteLine($"[Chat] [{res.Nickname}]: {res.Message}");
                        }
                        break;
                    
                    default:
                        Console.WriteLine($"[Recv] Unknown Packet ID: {recvId}, Size: {recvSize}");
                        break;
                }
            }
            catch (Exception ex)
            {
                if (_isConnected) Console.WriteLine($"[Disconnection] 서버와 연결 끊김: {ex.Message}");
                _isConnected = false;
                break;
            }
        }
    }
}