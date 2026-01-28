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

    // [수정] 하드코딩된 고정 ID (이 값은 절대 변하지 않음)
    const string FIXED_DEVICE_ID = "MY_TEST_ID_0001";

    // 현재 사용할 ID (처음에는 고정 ID로 시작)
    static string _deviceId = FIXED_DEVICE_ID;

    static string _myNickname = "Unknown";
    static ulong _myPlayerId = 0;

    // [1] 로컬 패킷 ID 정의
    enum MsgId : ushort
    {
        PKT_NONE = 0,
        C_LOGIN = 1, S_LOGIN = 2,
        C_REGISTER = 3, S_REGISTER = 4,
        C_ENTER_GAME = 5, S_PLAYER_INFO = 6,
        C_CHAT = 7, S_CHAT = 8,
        S_NOTICE = 9,
        C_UPGRADE_HARDWARE = 10, S_UPGRADE_HARDWARE = 11,
        C_ENTER_ROOM = 20, S_ENTER_ROOM = 21,
        C_LEAVE_ROOM = 22, S_LEAVE_ROOM = 23,
        S_SPAWN_USER = 24, S_DESPAWN_USER = 25,
        C_CREATE_ROOM = 40, S_CREATE_ROOM = 41,
        C_ROOM_LIST = 42, S_ROOM_LIST = 43,
        C_CREATE_CREW = 50, S_CREATE_CREW = 51,
        C_CREW_LIST = 52, S_CREW_LIST = 53,
        C_JOIN_CREW_REQ = 54, S_JOIN_CREW_REQ = 55,
        C_JOIN_CREW_ACCEPT = 56, S_JOIN_CREW_ACCEPT = 57,
        C_LEAVE_CREW = 58, S_LEAVE_CREW = 59,
        C_KICK_CREW_MEMBER = 60, S_KICK_CREW_MEMBER = 61,
        C_CREW_MEMBER_LIST = 62, S_CREW_MEMBER_LIST = 63
    }

    // [추가] ID를 랜덤으로 변경하는 함수 (새 계정 만들기용)
    static void GenerateRandomDeviceId()
    {
        _deviceId = "DEVICE_" + new Random().Next(10000, 99999);
        _myPlayerId = 0; // 플레이어 정보 초기화
        _myNickname = "Unknown";
        Console.WriteLine($"\n[Info] 새로운 랜덤 Device ID 발급됨: {_deviceId}");
        Console.WriteLine("이제 '1. 회원가입'을 진행하세요.");
    }

    // [추가] ID를 고정값으로 복구하는 함수
    static void ResetToFixedDeviceId()
    {
        _deviceId = FIXED_DEVICE_ID;
        _myPlayerId = 0;
        _myNickname = "Unknown";
        Console.WriteLine($"\n[Info] 고정 Device ID로 복구됨: {_deviceId}");
        Console.WriteLine("이제 '2. 로그인'을 진행하세요.");
    }

    static void Main(string[] args)
    {
        try
        {
            Console.WriteLine($"[Client] Current Device ID: {_deviceId}");
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");

            _client = new TcpClient("127.0.0.1", 7777);
            _stream = _client.GetStream();
            _isConnected = true;
            Console.WriteLine("[Client] Connected!");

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
                    case ConsoleKey.U: SendUpgradeHardware(); break;
                    case ConsoleKey.D4: SendRoomList(); break;
                    case ConsoleKey.D5: SendCreateRoom(); break;
                    case ConsoleKey.D6: SendEnterRoom(); break;
                    case ConsoleKey.D7: SendLeaveRoom(); break;
                    case ConsoleKey.D8: SendCreateCrew(); break;
                    case ConsoleKey.D9: SendCrewList(); break;
                    case ConsoleKey.D0: SendJoinCrewReq(); break;
                    case ConsoleKey.A: SendJoinCrewAccept(); break;
                    case ConsoleKey.M: SendCrewMemberList(); break;
                    case ConsoleKey.L: SendLeaveCrew(); break;
                    case ConsoleKey.K: SendKickCrewMember(); break;

                    // [추가] ID 제어 기능
                    case ConsoleKey.R: GenerateRandomDeviceId(); break; // 랜덤 ID
                    case ConsoleKey.F: ResetToFixedDeviceId(); break;   // 고정 ID 복구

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
        Console.WriteLine($"[ID: {_deviceId}] [Nick: {_myNickname}] [UID: {_myPlayerId}]");
        Console.WriteLine("[1] 회원가입   [2] 로그인 (자동 진입)   [3] 채팅");
        Console.WriteLine("[U] 하드웨어 업그레이드 (성장)");
        Console.WriteLine("---------------- [ Room ] -----------------");
        Console.WriteLine("[4] 방 목록    [5] 방 생성");
        Console.WriteLine("[6] 방 입장    [7] 방 퇴장");
        Console.WriteLine("---------------- [ Crew ] -----------------");
        Console.WriteLine("[8] 크루 생성  [9] 크루 목록");
        Console.WriteLine("[0] 가입 신청  [A] 가입 승인");
        Console.WriteLine("[M] 멤버 조회  [L] 크루 탈퇴");
        Console.WriteLine("[K] 멤버 추방");
        Console.WriteLine("---------------- [ ID Control ] -----------");
        Console.WriteLine("[R] 랜덤 ID 생성 (새 계정용)");
        Console.WriteLine("[F] 고정 ID 복구 (기존 계정용)");
        Console.WriteLine("[Q] 종료");
        Console.Write("명령 선택: ");
    }

    // --- [전송 함수들] ---
    static void SendRegister()
    {
        Console.Write("닉네임 입력 (엔터=랜덤): ");
        string nick = Console.ReadLine();
        if (string.IsNullOrEmpty(nick)) nick = "User_" + new Random().Next(100, 999);
        C_Register pkt = new C_Register { AuthType = "DEVICE", AuthKey = _deviceId, Nickname = nick };
        SendPacket(pkt, (ushort)MsgId.C_REGISTER);
        Console.WriteLine($"[Send] 회원가입 요청 (닉네임: {nick})");
    }

    static void SendLogin()
    {
        C_Login pkt = new C_Login { AuthType = "DEVICE", AuthKey = _deviceId };
        SendPacket(pkt, (ushort)MsgId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청");
    }

    static void SendEnterGame()
    {
        if (_myPlayerId == 0) return;
        C_EnterGame pkt = new C_EnterGame { PlayerUid = _myPlayerId };
        SendPacket(pkt, (ushort)MsgId.C_ENTER_GAME);
        Console.WriteLine($"[Send] 게임 진입 요청 (UID: {_myPlayerId})");
    }

    static void SendChat() { Console.Write("메시지: "); string msg = Console.ReadLine(); if (string.IsNullOrEmpty(msg)) return; C_Chat pkt = new C_Chat { Message = msg, Type = ChatType.Normal }; SendPacket(pkt, (ushort)MsgId.C_CHAT); }
    static void SendRoomList() { SendPacket(new C_RoomList(), (ushort)MsgId.C_ROOM_LIST); Console.WriteLine("[Send] 방 목록 요청"); }
    static void SendCreateRoom() { Console.Write("방 제목: "); string title = Console.ReadLine(); C_CreateRoom pkt = new C_CreateRoom { Title = title }; SendPacket(pkt, (ushort)MsgId.C_CREATE_ROOM); }
    static void SendEnterRoom() { Console.Write("방 번호: "); int.TryParse(Console.ReadLine(), out int id); C_EnterRoom pkt = new C_EnterRoom { RoomId = id }; SendPacket(pkt, (ushort)MsgId.C_ENTER_ROOM); }
    static void SendLeaveRoom() { SendPacket(new C_LeaveRoom(), (ushort)MsgId.C_LEAVE_ROOM); Console.WriteLine("[Send] 퇴장 요청"); }
    static void SendCreateCrew()
    {
        Console.Write("크루명: ");
        string name = Console.ReadLine();
        Console.Write("공지사항 (엔터=Welcome): ");
        string notice = Console.ReadLine();
        if (string.IsNullOrEmpty(notice)) notice = "Welcome!";
        C_CreateCrew pkt = new C_CreateCrew { Name = name, Notice = notice };
        SendPacket(pkt, (ushort)MsgId.C_CREATE_CREW);
        Console.WriteLine($"[Send] 크루 생성 요청 (이름: {name})");
    }

    static void SendCrewList()
    {
        Console.Write("검색어 (엔터=전체): ");
        string keyword = Console.ReadLine();
        SendPacket(new C_CrewList { SearchKeyword = keyword ?? "" }, (ushort)MsgId.C_CREW_LIST);
        Console.WriteLine($"[Send] 크루 목록 요청{(string.IsNullOrEmpty(keyword) ? "" : $" (검색: {keyword})")}");
    }
    static void SendJoinCrewReq() { Console.Write("크루ID: "); int.TryParse(Console.ReadLine(), out int id); SendPacket(new C_JoinCrewReq { CrewId = id }, (ushort)MsgId.C_JOIN_CREW_REQ); }
    static void SendJoinCrewAccept() { Console.Write("타겟UID: "); ulong.TryParse(Console.ReadLine(), out ulong uid); SendPacket(new C_JoinCrewAccept { TargetUid = uid, IsAccept = true }, (ushort)MsgId.C_JOIN_CREW_ACCEPT); }
    static void SendCrewMemberList() { SendPacket(new C_CrewMemberList(), (ushort)MsgId.C_CREW_MEMBER_LIST); }
    static void SendLeaveCrew() { SendPacket(new C_LeaveCrew(), (ushort)MsgId.C_LEAVE_CREW); }
    static void SendKickCrewMember() { Console.Write("타겟UID: "); ulong.TryParse(Console.ReadLine(), out ulong uid); SendPacket(new C_KickCrewMember { TargetUid = uid }, (ushort)MsgId.C_KICK_CREW_MEMBER); }

    static void SendUpgradeHardware()
    {
        Console.WriteLine("1: CPU  |  2: RAM  |  3: Network");
        Console.Write("업그레이드 타입 입력: ");
        if (int.TryParse(Console.ReadLine(), out int type))
        {
            C_UpgradeHardware pkt = new C_UpgradeHardware { HardwareType = type };
            SendPacket(pkt, (ushort)MsgId.C_UPGRADE_HARDWARE);
            Console.WriteLine($"[Send] 업그레이드 요청 (Type: {type})");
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

    static void ReceiveLoop()
    {
        byte[] headerBuffer = new byte[HEADER_SIZE];
        while (_isConnected)
        {
            try
            {
                if (!ReadExact(_stream, headerBuffer, HEADER_SIZE)) break;
                ushort recvSize = BitConverter.ToUInt16(headerBuffer, 0);
                ushort recvId = BitConverter.ToUInt16(headerBuffer, 2);
                int bodySize = recvSize - HEADER_SIZE;
                byte[] bodyBuffer = new byte[bodySize];
                if (!ReadExact(_stream, bodyBuffer, bodySize)) break;
                HandlePacket((MsgId)recvId, bodyBuffer);
            }
            catch { _isConnected = false; break; }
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
            case MsgId.S_REGISTER:
                var register = S_Register.Parser.ParseFrom(data);
                Console.WriteLine($"[Register] Success: {register.Success}, Msg: {register.Message}");
                break;

            case MsgId.S_LOGIN:
                var login = S_Login.Parser.ParseFrom(data);
                Console.WriteLine($"[Login] Success: {login.Success}, Msg: {login.Message}, UID: {login.PlayerUid}");
                if (login.Success)
                {
                    _myPlayerId = login.PlayerUid;
                    SendEnterGame();
                }
                break;

            case MsgId.S_PLAYER_INFO:
                var info = S_PlayerInfo.Parser.ParseFrom(data);
                _myNickname = info.Nickname;
                _myPlayerId = info.PlayerUid;
                Console.WriteLine("\n[MyInfo Recv] ===================================");
                Console.WriteLine($" 닉네임: {info.Nickname} (UID: {info.PlayerUid})");
                Console.WriteLine($" 재화: {info.Gold} Gold, {info.Dia} Dia");
                Console.WriteLine($" 레벨: {info.Level} (Exp: {info.Exp})");
                Console.WriteLine($" 스펙: CPU Lv.{info.CpuLevel} | RAM Lv.{info.RamLevel} | Net Lv.{info.NetworkLevel}");
                Console.WriteLine($" 크루: {(info.CrewId > 0 ? info.CrewName : "없음")}");
                Console.WriteLine("=================================================");
                break;

            case MsgId.S_UPGRADE_HARDWARE:
                var upgrade = S_UpgradeHardware.Parser.ParseFrom(data);
                string hwName = (upgrade.HardwareType == 1) ? "CPU" : (upgrade.HardwareType == 2) ? "RAM" : "Network";
                if (upgrade.Success)
                {
                    Console.WriteLine($"[Upgrade SUCCESS] {hwName} -> Lv.{upgrade.NewLevel}");
                    // [주의] .proto 필드명 확인 필요 (RemainGold vs RemainCredits)
                    Console.WriteLine($"                  남은 돈: {upgrade.RemainGold}");
                }
                else
                    Console.WriteLine($"[Upgrade FAILED] {upgrade.Message}");
                break;

            // --- [수정] 크루 목록 상세 출력 ---
            case MsgId.S_CREW_LIST:
                var crewList = S_CrewList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew List] 총 {crewList.Crews.Count}개 크루");
                Console.WriteLine("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
                foreach (var crew in crewList.Crews)
                {
                    Console.WriteLine($" [{crew.CrewId}] {crew.Name}");
                    Console.WriteLine($"     대장: {crew.MasterName} | 멤버: {crew.MemberCount}명");
                    if (!string.IsNullOrEmpty(crew.Notice))
                        Console.WriteLine($"     공지: {crew.Notice}");
                    Console.WriteLine("──────────────────────────────────────────");
                }
                break;

            case MsgId.S_CREATE_CREW:
                var create = S_CreateCrew.Parser.ParseFrom(data);
                if (create.Success)
                    Console.WriteLine($"[Create Crew] ✓ 크루 생성 성공 - ID: {create.CrewId}, 이름: {create.Name}");
                else
                    Console.WriteLine($"[Create Crew] ✗ 생성 실패: {create.Message}");
                break;

            case MsgId.S_JOIN_CREW_REQ:
                var joinReq = S_JoinCrewReq.Parser.ParseFrom(data);
                if (joinReq.Success)
                    Console.WriteLine($"[Join Req] ✓ {joinReq.Message}");
                else
                    Console.WriteLine($"[Join Req] ✗ {joinReq.Message}");
                break;

            case MsgId.S_JOIN_CREW_ACCEPT:
                var acc = S_JoinCrewAccept.Parser.ParseFrom(data);
                if (acc.Success)
                    Console.WriteLine($"[Join Accept] ✓ {acc.TargetNickname}님 가입 {(acc.IsAccept ? "승인" : "거절")} 완료");
                else
                    Console.WriteLine($"[Join Accept] ✗ 처리 실패 (권한 없음 또는 대상 없음)");
                break;

            // --- [수정] 멤버 목록 상세 출력 ---
            case MsgId.S_CREW_MEMBER_LIST:
                var memList = S_CrewMemberList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew Members] 크루 ID: {memList.CrewId} | 총 {memList.Members.Count}명");
                Console.WriteLine("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
                foreach (var mem in memList.Members)
                {
                    string role = (mem.Role == CrewRole.RoleMaster) ? "👑 길드장" :
                                  (mem.Role == CrewRole.RoleSubMaster) ? "⭐ 부길장" : "   멤버";
                    string online = mem.IsOnline ? "🟢" : "⚫";
                    Console.WriteLine($" {online} {role} | {mem.Nickname} (UID: {mem.PlayerUid}) Lv.{mem.Level}");
                }
                Console.WriteLine("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━");
                break;

            case MsgId.S_LEAVE_CREW:
                var leaveCrew = S_LeaveCrew.Parser.ParseFrom(data);
                if (leaveCrew.Success)
                    Console.WriteLine($"[Leave Crew] ✓ {leaveCrew.Message}");
                else
                    Console.WriteLine($"[Leave Crew] ✗ {leaveCrew.Message}");
                break;

            case MsgId.S_KICK_CREW_MEMBER:
                var kick = S_KickCrewMember.Parser.ParseFrom(data);
                if (kick.Success)
                    Console.WriteLine($"[Kick] ✓ UID {kick.TargetUid}님을 추방했습니다.");
                else
                    Console.WriteLine($"[Kick] ✗ 추방 실패");
                break;

            case MsgId.S_CHAT:
                var chat = S_Chat.Parser.ParseFrom(data);
                Console.WriteLine($"[Chat] {chat.Message}");
                break;

            case MsgId.S_ROOM_LIST:
                var roomList = S_RoomList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Room List] 총 {roomList.Rooms.Count}개 방");
                foreach (var room in roomList.Rooms)
                {
                    Console.WriteLine($" - [{room.RoomId}] {room.Title} (인원: {room.CurrentCount}명)");
                }
                Console.WriteLine("-------------------------------------------");
                break;

            case MsgId.S_CREATE_ROOM:
                var createRoom = S_CreateRoom.Parser.ParseFrom(data);
                if (createRoom.Success)
                    Console.WriteLine($"[Create Room] 방 생성 성공 - ID: {createRoom.RoomId}, 제목: {createRoom.Title}");
                else
                    Console.WriteLine($"[Create Room] 방 생성 실패");
                break;

            case MsgId.S_ENTER_ROOM:
                var enterRoom = S_EnterRoom.Parser.ParseFrom(data);
                if (enterRoom.Success)
                    Console.WriteLine($"[Enter Room] 입장 성공 - Room ID: {enterRoom.RoomId}");
                else
                    Console.WriteLine($"[Enter Room] 입장 실패");
                break;

            case MsgId.S_LEAVE_ROOM:
                var leaveRoom = S_LeaveRoom.Parser.ParseFrom(data);
                if (leaveRoom.Success)
                    Console.WriteLine($"[Leave Room] 퇴장 성공 - 이전 Room ID: {leaveRoom.PrevRoomId}");
                break;

            case MsgId.S_SPAWN_USER:
                var spawn = S_SpawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[Spawn] {spawn.Nickname}님이 방에 들어왔습니다.");
                break;

            case MsgId.S_DESPAWN_USER:
                var despawn = S_DespawnUser.Parser.ParseFrom(data);
                Console.WriteLine($"[Despawn] UID {despawn.PlayerUid}님이 방을 나갔습니다.");
                break;

            case MsgId.S_NOTICE:
                var notice = S_Notice.Parser.ParseFrom(data);
                Console.WriteLine($"[공지] {notice.NoticeText}");
                break;

            default:
                Console.WriteLine($"[Recv] Unknown Packet ID: {id}");
                break;
        }
    }
}