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

    static string _deviceId = "DEVICE_" + new Random().Next(1000, 9999);
    static string _myNickname = "Unknown";
    static ulong _myPlayerId = 0; // [NEW] 내 UID 저장용

    // [1] 로컬 패킷 ID 정의 
    enum MsgId : ushort
    {
        PKT_NONE = 0,
        C_LOGIN = 1, S_LOGIN = 2,
        C_REGISTER = 3, S_REGISTER = 4,
        C_ENTER_GAME = 5, S_PLAYER_INFO = 6, // [Check] 게임 진입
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
                    case ConsoleKey.Q:
                        _isConnected = false;
                        _client.Close();
                        return;
                }
                System.Threading.Thread.Sleep(200);
            }
        }
        catch (Exception e) { Console.WriteLine($"Error: {e.Message}"); }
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
        Console.WriteLine("-------------------------------------------");
        Console.WriteLine("[Q] 종료");
        Console.Write("명령 선택: ");
    }

    // --- [전송 함수들] ---
    static void SendRegister() { C_Register pkt = new C_Register { AuthType = "DEVICE", AuthKey = _deviceId, Nickname = "User_" + new Random().Next(100, 999) }; SendPacket(pkt, (ushort)MsgId.C_REGISTER); Console.WriteLine($"[Send] 회원가입 요청"); }

    static void SendLogin()
    {
        C_Login pkt = new C_Login { AuthType = "DEVICE", AuthKey = _deviceId };
        SendPacket(pkt, (ushort)MsgId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청");
    }

    // [NEW] 게임 진입 요청 (로그인 성공 후 호출됨)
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
    static void SendCreateCrew() { Console.Write("크루명: "); string n = Console.ReadLine(); C_CreateCrew pkt = new C_CreateCrew { Name = n, Notice = "Welcome" }; SendPacket(pkt, (ushort)MsgId.C_CREATE_CREW); }
    static void SendCrewList() { SendPacket(new C_CrewList(), (ushort)MsgId.C_CREW_LIST); }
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
            case MsgId.S_LOGIN:
                var login = S_Login.Parser.ParseFrom(data);
                Console.WriteLine($"[Login] Success: {login.Success}, Msg: {login.Message}, UID: {login.PlayerUid}");

                if (login.Success)
                {
                    // [핵심] 로그인 성공 시 -> UID 저장 후 -> 게임 진입 요청 자동 전송
                    _myPlayerId = login.PlayerUid;
                    SendEnterGame();
                }
                break;

            case MsgId.S_PLAYER_INFO:
                var info = S_PlayerInfo.Parser.ParseFrom(data);
                _myNickname = info.Nickname;
                _myPlayerId = info.PlayerUid; // 확실하게 갱신
                Console.WriteLine("\n[MyInfo Recv] ===================================");
                Console.WriteLine($" 닉네임: {info.Nickname} (UID: {info.PlayerUid})");
                Console.WriteLine($" 재화: {info.Gold} Credits, {info.Dia} Dia");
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
                    Console.WriteLine($"                  남은 돈: {upgrade.RemainGold}");
                }
                else
                    Console.WriteLine($"[Upgrade FAILED] {upgrade.Message}");
                break;

            // ... 기존 핸들러들
            case MsgId.S_CHAT: Console.WriteLine($"[Chat] {S_Chat.Parser.ParseFrom(data).Message}"); break;
            case MsgId.S_ROOM_LIST: Console.WriteLine("[Room List] Received."); break;
            case MsgId.S_CREW_LIST: Console.WriteLine("[Crew List] Received."); break;
            case MsgId.S_CREATE_CREW: Console.WriteLine($"[Create Crew] {S_CreateCrew.Parser.ParseFrom(data).Message}"); break;
            case MsgId.S_JOIN_CREW_REQ: Console.WriteLine($"[Join Req] {S_JoinCrewReq.Parser.ParseFrom(data).Message}"); break;
            case MsgId.S_JOIN_CREW_ACCEPT: var acc = S_JoinCrewAccept.Parser.ParseFrom(data); Console.WriteLine($"[Join Result] {acc.TargetNickname} -> {(acc.IsAccept ? "승인" : "거절")}"); break;
            case MsgId.S_CREW_MEMBER_LIST: Console.WriteLine("[Crew Members] Received."); break;
            case MsgId.S_LEAVE_CREW: Console.WriteLine($"[Leave Crew] {S_LeaveCrew.Parser.ParseFrom(data).Message}"); break;
            case MsgId.S_KICK_CREW_MEMBER: Console.WriteLine($"[Kick] Success: {S_KickCrewMember.Parser.ParseFrom(data).Success}"); break;

            default:
                // Console.WriteLine($"[Recv] Unknown Packet: {id}");
                break;
        }
    }
}