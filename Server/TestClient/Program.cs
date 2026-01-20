using System;
using System.Net.Sockets;
using System.IO;
using System.Threading.Tasks;
using System.Text;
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
    static string _myNickname = "Unknown"; // 현재 내 닉네임

    // [1] 패킷 ID 정의 (Protocol.proto와 일치해야 함)
    enum PacketId : ushort
    {
        PKT_NONE = 0,
        C_LOGIN = 1, S_LOGIN = 2,
        C_REGISTER = 3, S_REGISTER = 4,
        C_ENTER_GAME = 5, S_PLAYER_INFO = 6,
        C_CHAT = 7, S_CHAT = 8,
        S_NOTICE = 9,
        
        // 룸 관련
        C_ENTER_ROOM = 20, S_ENTER_ROOM = 21,
        C_LEAVE_ROOM = 22, S_LEAVE_ROOM = 23,
        S_SPAWN_USER = 24, S_DESPAWN_USER = 25,
        
        // 방 생성/목록
        C_CREATE_ROOM = 40, S_CREATE_ROOM = 41,
        C_ROOM_LIST = 42, S_ROOM_LIST = 43
    }

    static void Main(string[] args)
    {
        try
        {
            Console.WriteLine($"[Client] My Device ID: {_deviceId}");
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");
            
            _client = new TcpClient("127.0.0.1", 7777);
            _stream = _client.GetStream();
            _isConnected = true;
            Console.WriteLine("[Client] Connected!");

            // 수신 스레드 시작
            Task.Run(() => ReceiveLoop());

            while (_isConnected)
            {
                PrintMenu();
                
                var key = Console.ReadKey(intercept: true).Key;
                Console.WriteLine();

                switch (key)
                {
                    case ConsoleKey.D1: SendRegister(); break;
                    case ConsoleKey.D2: SendLogin(); break;
                    case ConsoleKey.D3: SendChat(); break;
                    case ConsoleKey.D4: SendRoomList(); break;
                    case ConsoleKey.D5: SendCreateRoom(); break;
                    case ConsoleKey.D6: SendEnterRoom(); break;
                    case ConsoleKey.D7: SendLeaveRoom(); break;
                    case ConsoleKey.Q:
                        _isConnected = false;
                        _client.Close();
                        return;
                }
                
                System.Threading.Thread.Sleep(200); 
            }
        }
        catch (Exception e)
        {
            Console.WriteLine($"Error: {e.Message}");
        }
    }

    static void PrintMenu()
    {
        Console.WriteLine("\n================ TEST MENU ================");
        Console.WriteLine($"[ID: {_deviceId}] [Nick: {_myNickname}]");
        Console.WriteLine("[1] 회원가입 (Register)");
        Console.WriteLine("[2] 로그인 (Login)");
        Console.WriteLine("[3] 채팅 (Chat)");
        Console.WriteLine("-------------------------------------------");
        Console.WriteLine("[4] 방 목록 조회 (Room List)");
        Console.WriteLine("[5] 방 생성 (Create Room)");
        Console.WriteLine("[6] 방 입장 (Enter Room)");
        Console.WriteLine("[7] 방 퇴장 (Leave Room -> Lobby)");
        Console.WriteLine("-------------------------------------------");
        Console.WriteLine("[Q] 종료");
        Console.Write("명령 선택: ");
    }

    // --- [전송 함수들] ---

    static void SendRegister()
    {
        Console.Write("닉네임 입력 (엔터시 랜덤): ");
        string nick = Console.ReadLine();
        if (string.IsNullOrEmpty(nick)) nick = "User_" + new Random().Next(100, 999);

        C_Register pkt = new C_Register { AuthType = "DEVICE", AuthKey = _deviceId, Nickname = nick };
        SendPacket(pkt, (ushort)PacketId.C_REGISTER);
        Console.WriteLine($"[Send] 회원가입 요청: {nick}");
    }

    static void SendLogin()
    {
        C_Login pkt = new C_Login { AuthType = "DEVICE", AuthKey = _deviceId };
        SendPacket(pkt, (ushort)PacketId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청");
    }

    static void SendChat()
    {
        Console.Write("메시지: ");
        string msg = Console.ReadLine();
        if (string.IsNullOrEmpty(msg)) return;

        C_Chat pkt = new C_Chat { Message = msg, ChannelId = 0 }; // 채널ID는 서버가 세션 보고 판단
        SendPacket(pkt, (ushort)PacketId.C_CHAT);
    }

    static void SendRoomList()
    {
        C_RoomList pkt = new C_RoomList();
        SendPacket(pkt, (ushort)PacketId.C_ROOM_LIST);
        Console.WriteLine("[Send] 방 목록 요청");
    }

    static void SendCreateRoom()
    {
        Console.Write("방 제목 입력: ");
        string title = Console.ReadLine();
        if (string.IsNullOrEmpty(title)) title = "Test Room";

        C_CreateRoom pkt = new C_CreateRoom { Title = title };
        SendPacket(pkt, (ushort)PacketId.C_CREATE_ROOM);
        Console.WriteLine($"[Send] 방 생성 요청: {title}");
    }

    static void SendEnterRoom()
    {
        Console.Write("입장할 방 번호(ID): ");
        if (int.TryParse(Console.ReadLine(), out int roomId))
        {
            C_EnterRoom pkt = new C_EnterRoom { RoomId = roomId };
            SendPacket(pkt, (ushort)PacketId.C_ENTER_ROOM);
            Console.WriteLine($"[Send] {roomId}번 방 입장 요청");
        }
    }

    static void SendLeaveRoom()
    {
        C_LeaveRoom pkt = new C_LeaveRoom();
        SendPacket(pkt, (ushort)PacketId.C_LEAVE_ROOM);
        Console.WriteLine("[Send] 방 퇴장 요청");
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

    // --- [수신 루프] ---
    static void ReceiveLoop()
    {
        byte[] headerBuffer = new byte[HEADER_SIZE];
        while (_isConnected)
        {
            try
            {
                // 1. Header
                if (!ReadExact(_stream, headerBuffer, HEADER_SIZE)) break;
                ushort recvSize = BitConverter.ToUInt16(headerBuffer, 0);
                ushort recvId = BitConverter.ToUInt16(headerBuffer, 2);

                // 2. Body
                int bodySize = recvSize - HEADER_SIZE;
                byte[] bodyBuffer = new byte[bodySize];
                if (!ReadExact(_stream, bodyBuffer, bodySize)) break;

                // 3. Handle
                HandlePacket((PacketId)recvId, bodyBuffer);
            }
            catch (Exception ex)
            {
                Console.WriteLine($"[Disconnected] {ex.Message}");
                _isConnected = false;
                break;
            }
        }
    }

    static bool ReadExact(NetworkStream stream, byte[] buffer, int size)
    {
        int totalRead = 0;
        while (totalRead < size)
        {
            int read = stream.Read(buffer, totalRead, size - totalRead);
            if (read == 0) return false;
            totalRead += read;
        }
        return true;
    }

    static void HandlePacket(PacketId id, byte[] data)
    {
        switch (id)
        {
            case PacketId.S_LOGIN:
                var login = S_Login.Parser.ParseFrom(data);
                Console.WriteLine($"[Login] Success: {login.Success}, Msg: {login.Message}");
                if (login.Success) Console.WriteLine(" -> 로그인 성공! 방 기능을 사용해보세요.");
                break;

            case PacketId.S_REGISTER:
                var reg = S_Register.Parser.ParseFrom(data);
                Console.WriteLine($"[Register] Success: {reg.Success}, Msg: {reg.Message}");
                break;

            case PacketId.S_CHAT:
                var chat = S_Chat.Parser.ParseFrom(data);
                Console.WriteLine($"[Chat] [{chat.Nickname}]: {chat.Message}");
                break;

            case PacketId.S_ROOM_LIST:
                var list = S_RoomList.Parser.ParseFrom(data);
                Console.WriteLine("\n[Room List] ------------------");
                foreach (var r in list.Rooms)
                {
                    Console.WriteLine($" - [{r.RoomId}] {r.Title} ({r.CurrentCount}명)");
                }
                Console.WriteLine("------------------------------");
                break;

            case PacketId.S_CREATE_ROOM:
                var create = S_CreateRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Create Room] ID: {create.RoomId}, Title: {create.Title}, Success: {create.Success}");
                break;

            case PacketId.S_ENTER_ROOM:
                var enter = S_EnterRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Enter Room] ID: {enter.RoomId}, Success: {enter.Success}");
                break;

            case PacketId.S_LEAVE_ROOM:
                var leave = S_LeaveRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Leave Room] Prev ID: {leave.PrevRoomId}, Success: {leave.Success}");
                break;

            case PacketId.S_SPAWN_USER:
                var spawn = S_SpawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[User Enter] {spawn.Nickname} (UID: {spawn.PlayerUid}) entered room.");
                break;

            case PacketId.S_DESPAWN_USER:
                var despawn = S_DespawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[User Leave] User (UID: {despawn.PlayerUid}) left room.");
                break;

            case PacketId.S_NOTICE:
                var noti = S_Notice.Parser.ParseFrom(data);
                Console.WriteLine($"[NOTICE] {noti.NoticeText}");
                break;

            default:
                Console.WriteLine($"[Recv] Unknown Packet: {id}");
                break;
        }
    }
}