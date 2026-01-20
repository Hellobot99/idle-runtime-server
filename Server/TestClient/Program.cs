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

    // 패킷 ID 정의 (서버의 Protocol.proto와 일치시켜야 함)
    enum PacketId : ushort
    {
        C_LOGIN = 1,
        S_LOGIN = 2,
        C_CHAT = 3,            // 추가 필요
        S_CHAT = 4,            // 추가 필요
    }

    static void Main(string[] args)
    {
        try
        {
            // 1. 서버 연결
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");
            _client = new TcpClient("127.0.0.1", 7777);
            _stream = _client.GetStream();
            _isConnected = true;
            Console.WriteLine("[Client] Connected!");

            // 2. 수신 스레드 시작 (서버 응답을 계속 받기 위함)
            Task.Run(() => ReceiveLoop());

            // 3. 테스트 시나리오 루프
            while (_isConnected)
            {
                Console.WriteLine("\n================ Persistence Test ================");
                Console.WriteLine("[1] 로그인 (LoadUser 테스트)");
                Console.WriteLine("[2] 채팅 보내기 (LogDAO + Redis List 테스트)");
                Console.WriteLine("[Q] 종료");
                Console.Write("명령 선택: ");

                var key = Console.ReadKey(intercept: true).Key;
                Console.WriteLine();

                switch (key)
                {
                    case ConsoleKey.D1:
                        SendLogin();
                        break;
                    case ConsoleKey.D2:
                        SendChat();
                        break;
                    case ConsoleKey.Q:
                        _isConnected = false;
                        _client.Close();
                        return;
                }
                
                // 패킷 전송 후 잠시 대기
                System.Threading.Thread.Sleep(500); 
            }
        }
        catch (Exception e)
        {
            Console.WriteLine($"Error: {e.Message}");
        }
    }

    // --- [패킷 전송 함수들] ---

    static void SendLogin()
    {
        C_Login pkt = new C_Login
        {
            UserId = "TestUser_01",
            Password = "password123"
        };
        SendPacket(pkt, (ushort)PacketId.C_LOGIN);
        Console.WriteLine("[Send] 로그인 요청 보냄 (DB에서 유저 로딩 확인 필요)");
    }

    static void SendChat()
    {
        // 서버에 C_Chat 메시지가 정의되어 있어야 합니다.
        // 예: message C_Chat { string msg = 1; }
        C_Chat pkt = new C_Chat 
        { 
            Message = "Hello DB Check! " + DateTime.Now.ToString("HH:mm:ss") 
        };
        SendPacket(pkt, (ushort)PacketId.C_CHAT);
        Console.WriteLine("[Send] 채팅 보냄 -> MySQL 'chat_logs' 테이블 확인하세요.");
    }

    static void SendPacket(IMessage packet, ushort packetId)
    {
        if (!_isConnected) return;

        byte[] bodyBytes = packet.ToByteArray();
        ushort size = (ushort)(HEADER_SIZE + bodyBytes.Length);

        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            bw.Write(size);
            bw.Write(packetId);
            bw.Write(bodyBytes);

            byte[] sendBuffer = ms.ToArray();
            _stream.Write(sendBuffer, 0, sendBuffer.Length);
        }
    }

    static void ReceiveLoop()
    {
        byte[] headerBuffer = new byte[HEADER_SIZE];

        while (_isConnected)
        {
            try
            {
                // 1. 헤더 읽기
                int bytesRead = _stream.Read(headerBuffer, 0, HEADER_SIZE);
                if (bytesRead == 0) break;

                ushort recvSize = BitConverter.ToUInt16(headerBuffer, 0);
                ushort recvId = BitConverter.ToUInt16(headerBuffer, 2);

                // 2. 바디 읽기
                int bodySize = recvSize - HEADER_SIZE;
                byte[] bodyBuffer = new byte[bodySize];
                
                int totalRead = 0;
                while (totalRead < bodySize)
                {
                    int read = _stream.Read(bodyBuffer, totalRead, bodySize - totalRead);
                    if (read == 0) break;
                    totalRead += read;
                }

                // 3. 패킷 처리 (로그 찍기)
                Console.WriteLine($"\n[Recv] ID: {recvId}, Size: {recvSize}");

                if (recvId == (ushort)PacketId.S_LOGIN)
                {
                    S_Login res = S_Login.Parser.ParseFrom(bodyBuffer);
                    Console.WriteLine($" -> 로그인 결과: {res.Success}");
                }
                // 여기에 S_CHAT, S_UPGRADE 등 응답 처리 추가
            }
            catch
            {
                if (_isConnected) Console.WriteLine("[Disconnection] 서버와 연결이 끊어졌습니다.");
                break;
            }
        }
    }
}