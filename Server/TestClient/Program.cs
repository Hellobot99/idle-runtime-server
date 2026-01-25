using System;
using System.Net.Sockets;
using System.IO;
using System.Threading.Tasks;
using System.Text;
using Google.Protobuf;
using GameClient.Network.Gen; // Protobuf 생성 코드가 포함된 네임스페이스

class Program
{
    const int HEADER_SIZE = 4;
    static TcpClient _client;
    static NetworkStream _stream;
    static bool _isConnected = false;

    // 테스트용 임시 디바이스 ID
    static string _deviceId = "DEVICE_" + new Random().Next(1000, 9999);
    static string _myNickname = "Unknown";

    // [1] 로컬 패킷 ID 정의 
    // (주의: Protobuf 자동 생성 파일에도 PacketId가 있으므로, 충돌 방지를 위해 이름을 MsgId로 변경)
    enum MsgId : ushort
    {
        PKT_NONE = 0,

        // 인증
        C_LOGIN = 1, S_LOGIN = 2,
        C_REGISTER = 3, S_REGISTER = 4,

        // 게임 진입
        C_ENTER_GAME = 5, S_PLAYER_INFO = 6,

        // 채팅
        C_CHAT = 7, S_CHAT = 8,
        S_NOTICE = 9,

        // 룸 관련
        C_ENTER_ROOM = 20, S_ENTER_ROOM = 21,
        C_LEAVE_ROOM = 22, S_LEAVE_ROOM = 23,
        S_SPAWN_USER = 24, S_DESPAWN_USER = 25,

        // 방 생성/목록
        C_CREATE_ROOM = 40, S_CREATE_ROOM = 41,
        C_ROOM_LIST = 42, S_ROOM_LIST = 43,

        // [NEW] 크루(길드) 관련
        C_CREATE_CREW = 50, S_CREATE_CREW = 51,
        C_CREW_LIST = 52, S_CREW_LIST = 53,
        C_JOIN_CREW_REQ = 54, S_JOIN_CREW_REQ = 55,
        C_JOIN_CREW_ACCEPT = 56, S_JOIN_CREW_ACCEPT = 57,
        C_LEAVE_CREW = 58, S_LEAVE_CREW = 59,
        C_KICK_CREW_MEMBER = 60, S_KICK_CREW_MEMBER = 61,
        C_CREW_MEMBER_LIST = 62, S_CREW_MEMBER_LIST = 63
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
                    // 기본 기능
                    case ConsoleKey.D1: SendRegister(); break;
                    case ConsoleKey.D2: SendLogin(); break;
                    case ConsoleKey.D3: SendChat(); break;

                    // 룸 기능
                    case ConsoleKey.D4: SendRoomList(); break;
                    case ConsoleKey.D5: SendCreateRoom(); break;
                    case ConsoleKey.D6: SendEnterRoom(); break;
                    case ConsoleKey.D7: SendLeaveRoom(); break;

                    // [NEW] 크루 기능
                    case ConsoleKey.D8: SendCreateCrew(); break;       // 크루 생성
                    case ConsoleKey.D9: SendCrewList(); break;         // 크루 목록
                    case ConsoleKey.D0: SendJoinCrewReq(); break;      // 가입 신청
                    case ConsoleKey.A: SendJoinCrewAccept(); break;    // 가입 승인
                    case ConsoleKey.M: SendCrewMemberList(); break;    // 멤버 조회
                    case ConsoleKey.L: SendLeaveCrew(); break;         // 크루 탈퇴
                    case ConsoleKey.K: SendKickCrewMember(); break;    // 멤버 추방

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
        Console.WriteLine("[1] 회원가입   [2] 로그인   [3] 채팅");
        Console.WriteLine("---------------- [ Room ] -----------------");
        Console.WriteLine("[4] 방 목록    [5] 방 생성");
        Console.WriteLine("[6] 방 입장    [7] 방 퇴장");
        Console.WriteLine("---------------- [ Crew ] -----------------");
        Console.WriteLine("[8] 크루 생성 (Create)  [9] 크루 목록 (List)");
        Console.WriteLine("[0] 가입 신청 (Join)    [A] 가입 승인 (Accept)");
        Console.WriteLine("[M] 멤버 조회 (Members) [L] 크루 탈퇴 (Leave)");
        Console.WriteLine("[K] 멤버 추방 (Kick - Master Only)");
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
        SendPacket(pkt, (ushort)MsgId.C_REGISTER);
        Console.WriteLine($"[Send] 회원가입 요청: {nick}");
    }

    static void SendLogin()
    {
        C_Login pkt = new C_Login { AuthType = "DEVICE", AuthKey = _deviceId };
        SendPacket(pkt, (ushort)MsgId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청");
    }

    static void SendChat()
    {
        Console.Write("메시지: ");
        string msg = Console.ReadLine();
        if (string.IsNullOrEmpty(msg)) return;

        // ChatType은 Protocol.proto에서 정의된 Enum입니다.
        // C# 생성 시 Prefix가 제거되어 ChatType.Normal이 됩니다.
        C_Chat pkt = new C_Chat { Message = msg, Type = ChatType.Normal };
        SendPacket(pkt, (ushort)MsgId.C_CHAT);
    }

    static void SendRoomList()
    {
        C_RoomList pkt = new C_RoomList();
        SendPacket(pkt, (ushort)MsgId.C_ROOM_LIST);
        Console.WriteLine("[Send] 방 목록 요청");
    }

    static void SendCreateRoom()
    {
        Console.Write("방 제목 입력: ");
        string title = Console.ReadLine();
        if (string.IsNullOrEmpty(title)) title = "Test Room";

        C_CreateRoom pkt = new C_CreateRoom { Title = title };
        SendPacket(pkt, (ushort)MsgId.C_CREATE_ROOM);
        Console.WriteLine($"[Send] 방 생성 요청: {title}");
    }

    static void SendEnterRoom()
    {
        Console.Write("입장할 방 번호(ID): ");
        if (int.TryParse(Console.ReadLine(), out int roomId))
        {
            C_EnterRoom pkt = new C_EnterRoom { RoomId = roomId };
            SendPacket(pkt, (ushort)MsgId.C_ENTER_ROOM);
            Console.WriteLine($"[Send] {roomId}번 방 입장 요청");
        }
    }

    static void SendLeaveRoom()
    {
        C_LeaveRoom pkt = new C_LeaveRoom();
        SendPacket(pkt, (ushort)MsgId.C_LEAVE_ROOM);
        Console.WriteLine("[Send] 방 퇴장 요청");
    }

    // --- [Crew 전송 함수들] ---

    static void SendCreateCrew()
    {
        Console.Write("크루 이름 입력: ");
        string name = Console.ReadLine();
        Console.Write("초기 공지사항: ");
        string notice = Console.ReadLine();

        if (string.IsNullOrEmpty(name)) return;

        C_CreateCrew pkt = new C_CreateCrew { Name = name, Notice = notice };
        SendPacket(pkt, (ushort)MsgId.C_CREATE_CREW);
        Console.WriteLine($"[Send] 크루 생성 요청: {name}");
    }

    static void SendCrewList()
    {
        Console.Write("검색어 (없으면 전체): ");
        string keyword = Console.ReadLine();

        C_CrewList pkt = new C_CrewList { SearchKeyword = keyword ?? "" };
        SendPacket(pkt, (ushort)MsgId.C_CREW_LIST);
        Console.WriteLine("[Send] 크루 목록 요청");
    }

    static void SendJoinCrewReq()
    {
        Console.Write("가입할 크루 ID: ");
        if (int.TryParse(Console.ReadLine(), out int crewId))
        {
            C_JoinCrewReq pkt = new C_JoinCrewReq { CrewId = crewId };
            SendPacket(pkt, (ushort)MsgId.C_JOIN_CREW_REQ);
            Console.WriteLine($"[Send] 크루({crewId}) 가입 신청");
        }
    }

    static void SendJoinCrewAccept()
    {
        Console.Write("승인할 유저 UID: ");
        if (ulong.TryParse(Console.ReadLine(), out ulong targetUid))
        {
            Console.Write("승인(y) / 거절(n): ");
            string input = Console.ReadLine();
            bool isAccept = (input?.ToLower() == "y");

            C_JoinCrewAccept pkt = new C_JoinCrewAccept { TargetUid = targetUid, IsAccept = isAccept };
            SendPacket(pkt, (ushort)MsgId.C_JOIN_CREW_ACCEPT);
            Console.WriteLine($"[Send] 유저({targetUid}) 가입 처리: {isAccept}");
        }
    }

    static void SendCrewMemberList()
    {
        C_CrewMemberList pkt = new C_CrewMemberList();
        SendPacket(pkt, (ushort)MsgId.C_CREW_MEMBER_LIST);
        Console.WriteLine("[Send] 내 크루 멤버 목록 조회");
    }

    static void SendLeaveCrew()
    {
        Console.Write("정말로 크루를 탈퇴하시겠습니까? (y/n): ");
        string confirm = Console.ReadLine();
        if (confirm?.ToLower() != "y")
        {
            Console.WriteLine("[Cancel] 크루 탈퇴 취소");
            return;
        }

        C_LeaveCrew pkt = new C_LeaveCrew();
        SendPacket(pkt, (ushort)MsgId.C_LEAVE_CREW);
        Console.WriteLine("[Send] 크루 탈퇴 요청");
    }

    static void SendKickCrewMember()
    {
        Console.Write("추방할 유저 UID: ");
        if (ulong.TryParse(Console.ReadLine(), out ulong targetUid))
        {
            Console.Write("정말로 추방하시겠습니까? (y/n): ");
            string confirm = Console.ReadLine();
            if (confirm?.ToLower() != "y")
            {
                Console.WriteLine("[Cancel] 추방 취소");
                return;
            }

            C_KickCrewMember pkt = new C_KickCrewMember { TargetUid = targetUid };
            SendPacket(pkt, (ushort)MsgId.C_KICK_CREW_MEMBER);
            Console.WriteLine($"[Send] 유저({targetUid}) 추방 요청");
        }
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
                HandlePacket((MsgId)recvId, bodyBuffer);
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

    static void HandlePacket(MsgId id, byte[] data)
    {
        switch (id)
        {
            case MsgId.S_LOGIN:
                var login = S_Login.Parser.ParseFrom(data);
                Console.WriteLine($"[Login] Success: {login.Success}, Msg: {login.Message}");
                if (login.Success) Console.WriteLine(" -> 로그인 성공!");
                break;

            case MsgId.S_PLAYER_INFO:
                var info = S_PlayerInfo.Parser.ParseFrom(data);
                Console.WriteLine($"[MyInfo] Nick: {info.Nickname}, Level: {info.Level}, Gold: {info.Gold}, Crew: {info.CrewName}");
                _myNickname = info.Nickname; // 닉네임 저장
                break;

            case MsgId.S_REGISTER:
                var reg = S_Register.Parser.ParseFrom(data);
                Console.WriteLine($"[Register] Success: {reg.Success}, Msg: {reg.Message}");
                break;

            case MsgId.S_CHAT:
                var chat = S_Chat.Parser.ParseFrom(data);
                Console.WriteLine($"[Chat] [{chat.Nickname}]: {chat.Message}");
                break;

            case MsgId.S_NOTICE:
                var noti = S_Notice.Parser.ParseFrom(data);
                Console.WriteLine($"[NOTICE] {noti.NoticeText}");
                break;

            // --- Room ---
            case MsgId.S_ROOM_LIST:
                var list = S_RoomList.Parser.ParseFrom(data);
                Console.WriteLine("\n[Room List] ------------------");
                foreach (var r in list.Rooms)
                    Console.WriteLine($" - [{r.RoomId}] {r.Title} ({r.CurrentCount}/{r.MaxCount})");
                Console.WriteLine("------------------------------");
                break;

            case MsgId.S_CREATE_ROOM:
                var create = S_CreateRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Create Room] ID: {create.RoomId}, Title: {create.Title}, Success: {create.Success}");
                break;

            case MsgId.S_ENTER_ROOM:
                var enter = S_EnterRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Enter Room] ID: {enter.RoomId}, Success: {enter.Success}");
                break;

            case MsgId.S_LEAVE_ROOM:
                var leave = S_LeaveRoom.Parser.ParseFrom(data);
                Console.WriteLine($"[Leave Room] Prev ID: {leave.PrevRoomId}, Success: {leave.Success}");
                break;

            case MsgId.S_SPAWN_USER:
                var spawn = S_SpawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[User Enter] {spawn.Nickname} (UID: {spawn.PlayerUid}) entered.");
                break;

            case MsgId.S_DESPAWN_USER:
                var despawn = S_DespawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[User Leave] UID: {despawn.PlayerUid} left.");
                break;

            // --- Crew (Guild) ---
            case MsgId.S_CREATE_CREW:
                var cCrew = S_CreateCrew.Parser.ParseFrom(data);
                Console.WriteLine($"[Create Crew] Success: {cCrew.Success}, ID: {cCrew.CrewId}, Name: {cCrew.Name}");
                break;

            case MsgId.S_CREW_LIST:
                var cList = S_CrewList.Parser.ParseFrom(data);
                Console.WriteLine("\n[Crew List] ------------------");
                foreach (var c in cList.Crews)
                {
                    Console.WriteLine($" - [ID:{c.CrewId}] {c.Name} (Master:{c.MasterName}) Members: {c.MemberCount}");
                }
                Console.WriteLine("------------------------------");
                break;

            case MsgId.S_JOIN_CREW_REQ:
                var cJoinReq = S_JoinCrewReq.Parser.ParseFrom(data);
                Console.WriteLine($"[Join Req] Success: {cJoinReq.Success}, Msg: {cJoinReq.Message}");
                break;

            case MsgId.S_JOIN_CREW_ACCEPT:
                var cJoinAcc = S_JoinCrewAccept.Parser.ParseFrom(data);
                string result = cJoinAcc.IsAccept ? "Accepted" : "Rejected";
                Console.WriteLine($"[Join Result] UID: {cJoinAcc.TargetUid}, Nick: {cJoinAcc.TargetNickname}, Result: {result}");
                break;

            case MsgId.S_CREW_MEMBER_LIST:
                var cMembers = S_CrewMemberList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew Members] ID: {cMembers.CrewId} ----------------");
                foreach (var m in cMembers.Members)
                {
                    string status = m.IsOnline ? "Online" : "Offline";
                    Console.WriteLine($" - {m.Nickname} (Role: {m.Role}) [{status}]");
                }
                Console.WriteLine("--------------------------------------");
                break;

            case MsgId.S_LEAVE_CREW:
                var cLeave = S_LeaveCrew.Parser.ParseFrom(data);
                Console.WriteLine($"[Leave Crew] Success: {cLeave.Success}, Msg: {cLeave.Message}");
                break;

            case MsgId.S_KICK_CREW_MEMBER:
                var cKick = S_KickCrewMember.Parser.ParseFrom(data);
                Console.WriteLine($"[Kick Member] Success: {cKick.Success}, TargetUID: {cKick.TargetUid}");
                break;

            default:
                Console.WriteLine($"[Recv] Unknown Packet: {id}");
                break;
        }
    }
}