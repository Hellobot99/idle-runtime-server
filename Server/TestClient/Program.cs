using System;
using System.Net.Sockets;
using System.IO;
using System.Threading.Tasks;
using System.Collections.Generic;
using Google.Protobuf;
using GameClient.Network.Gen;

class Program
{
    const int HEADER_SIZE = 4;
    static TcpClient _client;
    static NetworkStream _stream;
    static bool _isConnected = false;

    const string FIXED_DEVICE_ID = "MY_TEST_ID_0001";
    static string _deviceId = FIXED_DEVICE_ID;
    static string _myNickname = "Unknown";
    static ulong _myPlayerId = 0;
    static int _myIconId = 0;
    static int _myLevel = 0;
    static ulong _myExp = 0;
    static ulong _myCredits = 0;
    static ulong _myDia = 0;

    // [1] 로컬 패킷 ID 정의 (Protocol.proto와 일치해야 함)
    enum MsgId : ushort
    {
        PKT_NONE = 0,
        C_LOGIN = 1, S_LOGIN = 2,
        C_REGISTER = 3, S_REGISTER = 4,
        C_ENTER_GAME = 5, S_PLAYER_INFO = 6, S_UPDATE_GOODS = 7,
        C_CHAT = 8, S_CHAT = 9,
        S_NOTICE = 10,
        C_UPGRADE_HARDWARE = 11, S_UPGRADE_HARDWARE = 12,
        C_WHISPER = 13, S_WHISPER = 14,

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
        C_CREW_MEMBER_LIST = 62, S_CREW_MEMBER_LIST = 63,
        C_CREW_DONATE = 64, S_CREW_DONATE = 65,
        C_CREW_INFO = 66, S_CREW_INFO = 67,
        C_CREW_RANKING = 68, S_CREW_RANKING = 69,
        C_UPDATE_CREW_NOTICE = 70, S_UPDATE_CREW_NOTICE = 71,
        C_CHANGE_CREW_ROLE = 72, S_CHANGE_CREW_ROLE = 73,
        C_CREW_PENDING_LIST = 74, S_CREW_PENDING_LIST = 75,

        // MegaCorp
        C_ENTER_MEGACORP = 120, S_ENTER_MEGACORP = 121,
        C_CLEAR_MEGACORP = 122, S_CLEAR_MEGACORP = 123,
        C_MEGACORP_INFO = 124, S_MEGACORP_INFO = 125,
        C_FAIL_MEGACORP = 126, S_FAIL_MEGACORP = 127,

        // Tool
        C_TOOL_LIST = 80, S_TOOL_LIST = 81,
        C_BUY_TOOL = 82, S_BUY_TOOL = 83,
        C_EQUIP_TOOL = 84, S_EQUIP_TOOL = 85,
        C_UNEQUIP_TOOL = 86, S_UNEQUIP_TOOL = 87,

        // Infamy (악명/신분세탁)
        C_FORMAT = 90, S_FORMAT = 91,
        C_BUY_SKILL = 92, S_BUY_SKILL = 93,

        C_PING = 99, S_PONG = 100, S_ERROR = 101,

        // Daily Dungeon (일일 던전)
        C_DAILY_DUNGEON_INFO = 102, S_DAILY_DUNGEON_INFO = 103,
        C_ENTER_DAILY_DUNGEON = 104, S_ENTER_DAILY_DUNGEON = 105,
        C_CLEAR_DAILY_DUNGEON = 106, S_CLEAR_DAILY_DUNGEON = 107,

        // World Event (월드 이벤트)
        C_WORLD_EVENT_INFO = 110, S_WORLD_EVENT_INFO = 111,
        S_WORLD_EVENT_START = 112, S_WORLD_EVENT_END = 113,

        // Achievement (업적)
        C_ACHIEVEMENT_LIST = 130, S_ACHIEVEMENT_LIST = 131,
        S_ACHIEVEMENT_COMPLETE = 132,

        C_CHANGE_NICKNAME = 140,
        S_CHANGE_NICKNAME = 141,

        C_CHANGE_PROFILE_ICON = 170,
        S_CHANGE_PROFILE_ICON = 171,

        // Tutorial & Ending & Dialog
        C_TUTORIAL_CLEAR = 180, S_TUTORIAL_CLEAR = 181,
        C_ENDING_REQ = 182, S_ENDING = 183,
        C_DIALOG_CLEAR = 184, S_DIALOG_CLEAR = 185,

        // Manual Click & Offline Reward
        S_OFFLINE_REWARD = 150,
        C_MANUAL_CLICK = 151, S_MANUAL_CLICK = 152,

        // CPS Boost
        C_CPS_BOOST_LIST = 190, S_CPS_BOOST_LIST = 191,
        C_BUY_CPS_BOOST = 192, S_BUY_CPS_BOOST = 193,

        // 계정 삭제
        C_DELETE_ACCOUNT = 200, S_DELETE_ACCOUNT = 201,
    }

    static void GenerateRandomDeviceId()
    {
        _deviceId = "DEVICE_" + new Random().Next(10000, 99999);
        _myPlayerId = 0;
        _myNickname = "Unknown";
        Console.WriteLine($"\n[Info] 새로운 랜덤 Device ID 발급됨: {_deviceId}");
        Console.WriteLine("이제 '1. 회원가입'을 진행하세요.");
    }

    static void ResetToFixedDeviceId()
    {
        _deviceId = FIXED_DEVICE_ID;
        _myPlayerId = 0;
        _myNickname = "Unknown";
        Console.WriteLine($"\n[Info] 고정 Device ID로 복구됨: {_deviceId}");
        Console.WriteLine("이제 '2. 로그인'을 진행하세요.");
    }

    // =========================================================
    // 메인 루프
    // =========================================================

    static void Main(string[] args)
    {
        try
        {
            Console.WriteLine($"[Client] Current Device ID: {_deviceId}");
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");

            _client = new TcpClient("127.0.0.1", 7777);
            _stream = _client.GetStream();
            _isConnected = true;
            Console.WriteLine("[Client] Connected!\n");

            Task.Run(() => ReceiveLoop());

            while (_isConnected)
            {
                PrintMainMenu();
                var key = Console.ReadKey(intercept: true).Key;
                Console.WriteLine();

                switch (key)
                {
                    case ConsoleKey.D1: SubMenuAccount(); break;
                    case ConsoleKey.D2: SubMenuRoom(); break;
                    case ConsoleKey.D3: SubMenuCrew(); break;
                    case ConsoleKey.D4: SubMenuMegaCorp(); break;
                    case ConsoleKey.D5: SubMenuTool(); break;
                    case ConsoleKey.D6: SubMenuInfamy(); break;
                    case ConsoleKey.D7: SubMenuDailyDungeon(); break;
                    case ConsoleKey.D8: SubMenuWorldEvent(); break;
                    case ConsoleKey.D9: SendChat(); break;
                    case ConsoleKey.D0: SendAchievementList(); break;
                    case ConsoleKey.T: SubMenuTutorialEnding(); break;
                    case ConsoleKey.M: SubMenuManualClick(); break;
                    case ConsoleKey.B: SubMenuCpsBoost(); break;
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

    // =========================================================
    // 메인 메뉴 & 서브 메뉴
    // =========================================================

    static void PrintMainMenu()
    {
        Console.WriteLine("\n========== GAME TEST CLIENT ==========");
        Console.WriteLine($" ID: {_deviceId}");
        Console.WriteLine($" Nick: {_myNickname}  |  UID: {_myPlayerId}  |  Icon: {_myIconId}  |  Lv.{_myLevel}  |  Exp: {_myExp}  |  Credits: {_myCredits}  |  Dia: {_myDia}");
        Console.WriteLine("---------------------------------------");
        Console.WriteLine(" [1] 계정        가입 / 로그인 / ID");
        Console.WriteLine(" [2] 방          생성 / 입장 / 목록");
        Console.WriteLine(" [3] 크루        생성 / 가입 / 관리");
        Console.WriteLine(" [4] 메가코프    입장 / 클리어 / 조회");
        Console.WriteLine(" [5] 툴          목록 / 구매 / 장착");
        Console.WriteLine(" [6] 악명        신분세탁 / 스킬");
        Console.WriteLine(" [7] 일일 던전   조회 / 입장 / 클리어");
        Console.WriteLine(" [8] 월드 이벤트 활성 이벤트 조회");
        Console.WriteLine(" [9] 채팅        메시지 전송");
        Console.WriteLine(" [0] 업적        업적 목록 조회");
        Console.WriteLine(" [T] 튜토리얼/엔딩");
        Console.WriteLine(" [M] 수동 클릭   클릭 테스트");
        Console.WriteLine(" [B] CPS 부스트  다이아→크레딧 구매");
        Console.WriteLine(" [Q] 종료");
        Console.Write(" > ");
    }

    // ---- 1. 계정 ----
    static void SubMenuAccount()
    {
        Console.WriteLine("\n--- [ 계정 관리 ] ---");
        Console.WriteLine(" [1] 회원가입   [2] 로그인");
        Console.WriteLine(" [3] 하드웨어 업그레이드");
        Console.WriteLine(" [4] 닉네임 변경  [5] 프로필 아이콘 변경");
        Console.WriteLine(" [6] Google 가입  [7] Google 로그인");
        Console.WriteLine(" [8] 계정 삭제(게스트)  [9] 계정 삭제(구글)");
        Console.WriteLine(" [R] 랜덤 ID   [F] 고정 ID");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendRegister(); break;
            case ConsoleKey.D2: SendLogin(); break;
            case ConsoleKey.D3: SendUpgradeHardware(); break;
            case ConsoleKey.D4: SendChangeNickname(); break;
            case ConsoleKey.D5: SendChangeProfileIcon(); break;
            case ConsoleKey.D6: SendGoogleRegister(); break;
            case ConsoleKey.D7: SendGoogleLogin(); break;
            case ConsoleKey.D8: SendDeleteAccount(); break;
            case ConsoleKey.D9: SendGoogleDeleteAccount(); break;
            case ConsoleKey.R: GenerateRandomDeviceId(); break;
            case ConsoleKey.F: ResetToFixedDeviceId(); break;
        }
    }

    // ---- 2. 방 ----
    static void SubMenuRoom()
    {
        Console.WriteLine("\n--- [ 방 ] ---");
        Console.WriteLine(" [1] 방 목록   [2] 방 생성");
        Console.WriteLine(" [3] 방 입장   [4] 방 퇴장");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendRoomList(); break;
            case ConsoleKey.D2: SendCreateRoom(); break;
            case ConsoleKey.D3: SendEnterRoom(); break;
            case ConsoleKey.D4: SendLeaveRoom(); break;
        }
    }

    // ---- 3. 크루 ----
    static void SubMenuCrew()
    {
        Console.WriteLine("\n--- [ 크루 ] ---");
        Console.WriteLine(" [1] 크루 생성   [2] 크루 목록");
        Console.WriteLine(" [3] 가입 신청   [4] 가입 승인");
        Console.WriteLine(" [5] 멤버 조회   [6] 크루 탈퇴");
        Console.WriteLine(" [7] 멤버 추방   [8] 크레딧 기부");
        Console.WriteLine(" [9] 크루 정보   [0] 크루 랭킹");
        Console.WriteLine(" [A] 공지 수정   [B] 역할 변경");
        Console.WriteLine(" [C] 신청 목록");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendCreateCrew(); break;
            case ConsoleKey.D2: SendCrewList(); break;
            case ConsoleKey.D3: SendJoinCrewReq(); break;
            case ConsoleKey.D4: SendJoinCrewAccept(); break;
            case ConsoleKey.D5: SendCrewMemberList(); break;
            case ConsoleKey.D6: SendLeaveCrew(); break;
            case ConsoleKey.D7: SendKickCrewMember(); break;
            case ConsoleKey.D8: SendCrewDonate(); break;
            case ConsoleKey.D9: SendCrewInfo(); break;
            case ConsoleKey.D0: SendCrewRanking(); break;
            case ConsoleKey.A: SendUpdateCrewNotice(); break;
            case ConsoleKey.B: SendChangeCrewRole(); break;
            case ConsoleKey.C: SendCrewPendingList(); break;
        }
    }

    // ---- 4. 메가코프 ----
    static void SubMenuMegaCorp()
    {
        Console.WriteLine("\n--- [ 메가코프 ] ---");
        Console.WriteLine(" [1] 스테이지 입장   [2] 클리어");
        Console.WriteLine(" [3] 정보 조회       [4] 실패/중단");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendEnterMegaCorp(); break;
            case ConsoleKey.D2: SendClearMegaCorp(); break;
            case ConsoleKey.D3: SendMegaCorpInfo(); break;
            case ConsoleKey.D4: SendFailMegaCorp(); break;
        }
    }

    // ---- 5. 툴 ----
    static void SubMenuTool()
    {
        Console.WriteLine("\n--- [ 툴 ] ---");
        Console.WriteLine(" [1] 툴 목록   [2] 툴 구매");
        Console.WriteLine(" [3] 장착      [4] 해제");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendToolList(); break;
            case ConsoleKey.D2: SendBuyTool(); break;
            case ConsoleKey.D3: SendEquipTool(); break;
            case ConsoleKey.D4: SendUnequipTool(); break;
        }
    }

    // ---- 6. 악명 ----
    static void SubMenuInfamy()
    {
        Console.WriteLine("\n--- [ 악명 ] ---");
        Console.WriteLine(" [1] 신분 세탁 (Format)");
        Console.WriteLine(" [2] 악명 스킬 구매");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendFormat(); break;
            case ConsoleKey.D2: SendBuySkill(); break;
        }
    }

    // ---- 7. 일일 던전 ----
    static void SubMenuDailyDungeon()
    {
        Console.WriteLine("\n--- [ 일일 던전 ] ---");
        Console.WriteLine(" [1] 남은 횟수 조회");
        Console.WriteLine(" [2] 던전 입장");
        Console.WriteLine(" [3] 던전 클리어");
        Console.WriteLine(" [4] 빠른 실행 (입장+클리어)");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendDailyDungeonInfo(); break;
            case ConsoleKey.D2: SendEnterDailyDungeon(); break;
            case ConsoleKey.D3: SendClearDailyDungeon(); break;
            case ConsoleKey.D4: SendQuickDailyDungeon(); break;
        }
    }

    // ---- 8. 월드 이벤트 ----
    static void SubMenuWorldEvent()
    {
        Console.WriteLine("\n--- [ 월드 이벤트 ] ---");
        Console.WriteLine(" [1] 활성 이벤트 조회");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendWorldEventInfo(); break;
        }
    }

    // ---- T. 튜토리얼 / 엔딩 / 다이얼로그 ----
    static void SubMenuTutorialEnding()
    {
        Console.WriteLine("\n--- [ 튜토리얼 / 엔딩 / 다이얼로그 ] ---");
        Console.WriteLine(" [1] 튜토리얼 클리어  (레벨 0 → 1)");
        Console.WriteLine(" [2] 엔딩 요청        (최고 스테이지 7500 필요)");
        Console.WriteLine(" [3] 다이얼로그 언락  (ID 입력)");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendTutorialClear(); break;
            case ConsoleKey.D2: SendEndingReq(); break;
            case ConsoleKey.D3: SendDialogClear(); break;
        }
    }

    // ---- M. 수동 클릭 ----
    static void SubMenuManualClick()
    {
        Console.WriteLine("\n--- [ 수동 클릭 테스트 ] ---");
        Console.WriteLine(" [1] 클릭 10회");
        Console.WriteLine(" [2] 클릭 30회");
        Console.WriteLine(" [3] 클릭 50회 (최대)");
        Console.WriteLine(" [4] 클릭 100회 (초과 테스트)");
        Console.WriteLine(" [5] 커스텀 클릭 횟수");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendManualClick(10); break;
            case ConsoleKey.D2: SendManualClick(30); break;
            case ConsoleKey.D3: SendManualClick(50); break;
            case ConsoleKey.D4: SendManualClick(100); break;
            case ConsoleKey.D5: SendManualClickCustom(); break;
        }
    }

    // =========================================================
    // 전송 함수들
    // =========================================================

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
        C_Login pkt = new C_Login { AuthType = "DEVICE", AuthKey = _deviceId, ClientVersion = "1.0.0" };
        SendPacket(pkt, (ushort)MsgId.C_LOGIN);
        Console.WriteLine($"[Send] 로그인 요청");
    }

    static void SendGoogleRegister()
    {
        Console.Write("Google ID Token 붙여넣기: ");
        string token = Console.ReadLine();
        if (string.IsNullOrEmpty(token)) { Console.WriteLine("[Error] 토큰이 비어있습니다."); return; }

        Console.Write("닉네임 입력 (엔터=랜덤): ");
        string nick = Console.ReadLine();
        if (string.IsNullOrEmpty(nick)) nick = "GUser_" + new Random().Next(100, 999);

        C_Register pkt = new C_Register { AuthType = "GOOGLE", AuthKey = token, Nickname = nick };
        SendPacket(pkt, (ushort)MsgId.C_REGISTER);
        Console.WriteLine($"[Send] Google 회원가입 요청 (닉네임: {nick})");
    }

    static void SendGoogleLogin()
    {
        Console.Write("Google ID Token 붙여넣기: ");
        string token = Console.ReadLine();
        if (string.IsNullOrEmpty(token)) { Console.WriteLine("[Error] 토큰이 비어있습니다."); return; }

        C_Login pkt = new C_Login { AuthType = "GOOGLE", AuthKey = token, ClientVersion = "1.0.0" };
        SendPacket(pkt, (ushort)MsgId.C_LOGIN);
        Console.WriteLine($"[Send] Google 로그인 요청");
    }

    static void SendDeleteAccount()
    {
        Console.WriteLine($"[경고] 현재 Device ID({_deviceId})의 계정을 삭제합니다.");
        Console.Write("정말 삭제하시겠습니까? (yes 입력): ");
        string confirm = Console.ReadLine();
        if (confirm != "yes") { Console.WriteLine("[취소] 계정 삭제 취소됨"); return; }

        var pkt = new C_DeleteAccount { AuthType = "DEVICE", AuthKey = _deviceId };
        SendPacket(pkt, (ushort)MsgId.C_DELETE_ACCOUNT);
        Console.WriteLine($"[Send] 게스트 계정 삭제 요청 (DeviceId: {_deviceId})");
    }

    static void SendGoogleDeleteAccount()
    {
        Console.Write("삭제할 계정의 Google ID Token 붙여넣기: ");
        string token = Console.ReadLine();
        if (string.IsNullOrEmpty(token)) { Console.WriteLine("[Error] 토큰이 비어있습니다."); return; }

        Console.Write("정말 삭제하시겠습니까? (yes 입력): ");
        string confirm = Console.ReadLine();
        if (confirm != "yes") { Console.WriteLine("[취소] 계정 삭제 취소됨"); return; }

        var pkt = new C_DeleteAccount { AuthType = "GOOGLE", AuthKey = token };
        SendPacket(pkt, (ushort)MsgId.C_DELETE_ACCOUNT);
        Console.WriteLine($"[Send] Google 계정 삭제 요청");
    }

    static void SendEnterGame()
    {
        if (_myPlayerId == 0) return;
        C_EnterGame pkt = new C_EnterGame { PlayerUid = _myPlayerId };
        SendPacket(pkt, (ushort)MsgId.C_ENTER_GAME);
        Console.WriteLine($"[Send] 게임 진입 요청 (UID: {_myPlayerId})");
    }

    static void SendChat()
    {
        Console.WriteLine("[1] 일반(룸) [2] 전체 [3] 크루");
        Console.Write("채팅 타입: ");
        string typeInput = Console.ReadLine();
        ChatType chatType = typeInput switch {
            "1" => ChatType.Normal,
            "2" => ChatType.Global,
            "3" => ChatType.Crew,
            _ => ChatType.Global
        };

        Console.Write("메시지: ");
        string msg = Console.ReadLine();
        if (string.IsNullOrEmpty(msg)) return;
        C_Chat pkt = new C_Chat { Message = msg, Type = chatType };
        SendPacket(pkt, (ushort)MsgId.C_CHAT);
    }

    static void SendUpgradeHardware()
    {
        Console.WriteLine(" 1: CPU  |  2: RAM  |  3: Network");
        Console.Write(" 업그레이드 타입: ");
        if (int.TryParse(Console.ReadLine(), out int type))
        {
            SendPacket(new C_UpgradeHardware { HardwareType = type }, (ushort)MsgId.C_UPGRADE_HARDWARE);
            Console.WriteLine($"[Send] 업그레이드 요청 (Type: {type})");
        }
    }

    static void SendChangeNickname()
    {
        Console.WriteLine("\n[닉네임 변경]");
        Console.Write(" 새 닉네임 입력 (2~12자): ");
        string newNick = Console.ReadLine();

        if (string.IsNullOrEmpty(newNick)) return;

        var pkt = new C_ChangeNickname { NewNickname = newNick };
        SendPacket(pkt, (ushort)MsgId.C_CHANGE_NICKNAME);
        Console.WriteLine($"[Send] 닉네임 변경 요청 -> {newNick}");
    }

    static void SendChangeProfileIcon()
    {
        Console.WriteLine("\n[프로필 아이콘 변경]");
        Console.WriteLine($" 현재 아이콘 ID: {_myIconId}");
        Console.Write(" 새 아이콘 ID 입력: ");
        if (!int.TryParse(Console.ReadLine(), out int iconId)) return;

        var pkt = new C_ChangeProfileIcon { IconId = iconId };
        SendPacket(pkt, (ushort)MsgId.C_CHANGE_PROFILE_ICON);
        Console.WriteLine($"[Send] 프로필 아이콘 변경 요청 -> {iconId}");
    }

    // --- Room ---
    static void SendRoomList() { SendPacket(new C_RoomList(), (ushort)MsgId.C_ROOM_LIST); Console.WriteLine("[Send] 방 목록 요청"); }
    static void SendCreateRoom() { Console.Write(" 방 제목: "); string title = Console.ReadLine(); C_CreateRoom pkt = new C_CreateRoom { Title = title, MaxUserCount = 4 }; SendPacket(pkt, (ushort)MsgId.C_CREATE_ROOM); }
    static void SendEnterRoom() { Console.Write(" 방 번호: "); int.TryParse(Console.ReadLine(), out int id); C_EnterRoom pkt = new C_EnterRoom { RoomId = id }; SendPacket(pkt, (ushort)MsgId.C_ENTER_ROOM); }
    static void SendLeaveRoom() { SendPacket(new C_LeaveRoom(), (ushort)MsgId.C_LEAVE_ROOM); Console.WriteLine("[Send] 퇴장 요청"); }

    // --- Crew ---
    static void SendCreateCrew() { Console.Write(" 크루명: "); string name = Console.ReadLine(); C_CreateCrew pkt = new C_CreateCrew { Name = name, Notice = "Welcome!" }; SendPacket(pkt, (ushort)MsgId.C_CREATE_CREW); Console.WriteLine("[Send] 크루 생성 요청"); }
    static void SendCrewList() { SendPacket(new C_CrewList { SearchKeyword = "" }, (ushort)MsgId.C_CREW_LIST); Console.WriteLine("[Send] 크루 목록 요청"); }
    static void SendJoinCrewReq() { Console.Write(" 크루ID: "); int.TryParse(Console.ReadLine(), out int id); SendPacket(new C_JoinCrewReq { CrewId = id }, (ushort)MsgId.C_JOIN_CREW_REQ); }
    static void SendJoinCrewAccept() { Console.Write(" 타겟UID: "); ulong.TryParse(Console.ReadLine(), out ulong uid); SendPacket(new C_JoinCrewAccept { TargetUid = uid, IsAccept = true }, (ushort)MsgId.C_JOIN_CREW_ACCEPT); }
    static void SendCrewMemberList() { SendPacket(new C_CrewMemberList(), (ushort)MsgId.C_CREW_MEMBER_LIST); }
    static void SendLeaveCrew() { SendPacket(new C_LeaveCrew(), (ushort)MsgId.C_LEAVE_CREW); }
    static void SendKickCrewMember() { Console.Write(" 타겟UID: "); ulong.TryParse(Console.ReadLine(), out ulong uid); SendPacket(new C_KickCrewMember { TargetUid = uid }, (ushort)MsgId.C_KICK_CREW_MEMBER); }
    static void SendCrewDonate() { Console.Write(" 기부 크레딧: "); long.TryParse(Console.ReadLine(), out long amount); SendPacket(new C_CrewDonate { Amount = amount }, (ushort)MsgId.C_CREW_DONATE); }
    static void SendCrewInfo() { SendPacket(new C_CrewInfo(), (ushort)MsgId.C_CREW_INFO); Console.WriteLine("[Send] 크루 정보 요청"); }
    static void SendCrewRanking() { SendPacket(new C_CrewRanking(), (ushort)MsgId.C_CREW_RANKING); Console.WriteLine("[Send] 크루 랭킹 요청"); }
    static void SendUpdateCrewNotice()
    {
        Console.Write(" 새 공지사항: ");
        string notice = Console.ReadLine();
        if (string.IsNullOrEmpty(notice)) return;
        SendPacket(new C_UpdateCrewNotice { Notice = notice }, (ushort)MsgId.C_UPDATE_CREW_NOTICE);
        Console.WriteLine("[Send] 공지 수정 요청");
    }
    static void SendChangeCrewRole()
    {
        Console.Write(" 대상 UID: ");
        ulong.TryParse(Console.ReadLine(), out ulong uid);
        Console.WriteLine(" 역할:  1=일반  2=간부");
        Console.Write(" 역할: ");
        int.TryParse(Console.ReadLine(), out int role);
        SendPacket(new C_ChangeCrewRole { TargetUid = uid, NewRole = (CrewRole)role }, (ushort)MsgId.C_CHANGE_CREW_ROLE);
        Console.WriteLine($"[Send] 역할 변경 요청 (UID:{uid}, Role:{role})");
    }
    static void SendCrewPendingList() { SendPacket(new C_CrewPendingList(), (ushort)MsgId.C_CREW_PENDING_LIST); Console.WriteLine("[Send] 가입 신청 목록 요청"); }

    // --- MegaCorp ---
    static void SendEnterMegaCorp()
    {
        Console.Write(" 스테이지 ID (엔터=7001): ");
        string input = Console.ReadLine();
        int stageId = string.IsNullOrEmpty(input) ? 7001 : int.Parse(input);
        SendPacket(new C_EnterMegaCorp { StageId = stageId }, (ushort)MsgId.C_ENTER_MEGACORP);
        Console.WriteLine($"[Send] 메가코프 입장 요청 (Stage: {stageId})");
    }
    static void SendClearMegaCorp()
    {
        Console.Write(" 스테이지 ID: "); int.TryParse(Console.ReadLine(), out int stageId);
        Console.Write(" 딜량 (엔터=999999): "); string dmgInput = Console.ReadLine();
        long damage = string.IsNullOrEmpty(dmgInput) ? 999999 : long.Parse(dmgInput);
        SendPacket(new C_ClearMegaCorp { StageId = stageId, DamageDealt = damage }, (ushort)MsgId.C_CLEAR_MEGACORP);
        Console.WriteLine($"[Send] 메가코프 클리어 요청");
    }
    static void SendMegaCorpInfo() { SendPacket(new C_MegaCorpInfo(), (ushort)MsgId.C_MEGACORP_INFO); Console.WriteLine("[Send] 메가코프 정보 요청"); }
    static void SendFailMegaCorp()
    {
        Console.Write(" 스테이지 ID: ");
        int.TryParse(Console.ReadLine(), out int stageId);
        SendPacket(new C_FailMegaCorp { StageId = stageId }, (ushort)MsgId.C_FAIL_MEGACORP);
        Console.WriteLine($"[Send] 메가코프 실패/중단 요청 (Stage: {stageId})");
    }

    // --- Tool ---
    static void SendToolList() { SendPacket(new C_ToolList(), (ushort)MsgId.C_TOOL_LIST); Console.WriteLine("[Send] 툴 목록 요청"); }
    static void SendBuyTool() { Console.Write(" 구매할 툴 ID: "); int.TryParse(Console.ReadLine(), out int toolId); SendPacket(new C_BuyTool { ToolId = toolId }, (ushort)MsgId.C_BUY_TOOL); }
    static void SendEquipTool() { Console.Write(" 장착할 툴 ID: "); int.TryParse(Console.ReadLine(), out int toolId); SendPacket(new C_EquipTool { ToolId = toolId }, (ushort)MsgId.C_EQUIP_TOOL); }
    static void SendUnequipTool() { Console.Write(" 해제할 툴 ID: "); int.TryParse(Console.ReadLine(), out int toolId); SendPacket(new C_UnequipTool { ToolId = toolId }, (ushort)MsgId.C_UNEQUIP_TOOL); }

    // --- Infamy ---
    static void SendFormat()
    {
        Console.WriteLine(" !!! 경고 !!! 모든 레벨과 재화가 초기화됩니다.");
        Console.Write(" 정말 신분 세탁을 진행합니까? (y/n): ");
        if (Console.ReadLine().ToLower() == "y")
        {
            SendPacket(new C_Format(), (ushort)MsgId.C_FORMAT);
            Console.WriteLine("[Send] 신분 세탁(Format) 요청");
        }
    }
    static void SendBuySkill()
    {
        Console.WriteLine(" 1: 빠른 부팅 (50pt) | 2: 금수저 (100pt)");
        Console.Write(" 구매할 스킬 ID: ");
        if (int.TryParse(Console.ReadLine(), out int skillId))
        {
            SendPacket(new C_BuySkill { SkillId = skillId }, (ushort)MsgId.C_BUY_SKILL);
            Console.WriteLine($"[Send] 악명 스킬 구매 요청 (ID: {skillId})");
        }
    }

    // --- Daily Dungeon ---
    static void SendDailyDungeonInfo()
    {
        SendPacket(new C_DailyDungeonInfo(), (ushort)MsgId.C_DAILY_DUNGEON_INFO);
        Console.WriteLine("[Send] 일일 던전 정보 요청");
    }
    static void SendEnterDailyDungeon()
    {
        Console.WriteLine(" 던전 타입:  1=크레딧  2=툴");
        Console.Write(" 타입: ");
        int.TryParse(Console.ReadLine(), out int dungeonType);
        Console.WriteLine(" 난이도:  0=쉬움  1=보통  2=어려움  3=극악");
        Console.Write(" 난이도: ");
        int.TryParse(Console.ReadLine(), out int difficulty);
        SendPacket(new C_EnterDailyDungeon { DungeonType = dungeonType, Difficulty = difficulty },
                   (ushort)MsgId.C_ENTER_DAILY_DUNGEON);
        Console.WriteLine($"[Send] 던전 입장 요청 (타입: {dungeonType}, 난이도: {difficulty})");
    }
    static void SendClearDailyDungeon()
    {
        Console.WriteLine(" 던전 타입:  1=크레딧  2=툴");
        Console.Write(" 타입: ");
        int.TryParse(Console.ReadLine(), out int dungeonType);
        Console.WriteLine(" 난이도:  0=쉬움  1=보통  2=어려움  3=극악");
        Console.Write(" 난이도: ");
        int.TryParse(Console.ReadLine(), out int difficulty);
        SendPacket(new C_ClearDailyDungeon { DungeonType = dungeonType, Difficulty = difficulty },
                   (ushort)MsgId.C_CLEAR_DAILY_DUNGEON);
        Console.WriteLine($"[Send] 던전 클리어 요청 (타입: {dungeonType}, 난이도: {difficulty})");
    }
    static void SendQuickDailyDungeon()
    {
        Console.WriteLine(" 던전 타입:  1=크레딧  2=툴");
        Console.Write(" 타입: ");
        int.TryParse(Console.ReadLine(), out int dungeonType);
        Console.WriteLine(" 난이도:  0=쉬움  1=보통  2=어려움  3=극악");
        Console.Write(" 난이도: ");
        int.TryParse(Console.ReadLine(), out int difficulty);

        // 입장 → 클리어 연속 전송
        SendPacket(new C_EnterDailyDungeon { DungeonType = dungeonType, Difficulty = difficulty },
                   (ushort)MsgId.C_ENTER_DAILY_DUNGEON);
        SendPacket(new C_ClearDailyDungeon { DungeonType = dungeonType, Difficulty = difficulty },
                   (ushort)MsgId.C_CLEAR_DAILY_DUNGEON);
        Console.WriteLine($"[Send] 던전 빠른 실행 (타입: {dungeonType}, 난이도: {difficulty})");
    }

    // --- Tutorial / Ending / Dialog ---
    static void SendTutorialClear()
    {
        SendPacket(new C_TutorialClear(), (ushort)MsgId.C_TUTORIAL_CLEAR);
        Console.WriteLine("[Send] 튜토리얼 클리어 요청");
    }
    static void SendEndingReq()
    {
        SendPacket(new C_EndingReq(), (ushort)MsgId.C_ENDING_REQ);
        Console.WriteLine("[Send] 엔딩 요청");
    }
    static void SendDialogClear()
    {
        Console.WriteLine(" 다이얼로그 ID:");
        Console.WriteLine("  9001 = 튜토리얼  9002 = 엔딩  9003 = 포맷");
        Console.Write(" ID: ");
        if (!int.TryParse(Console.ReadLine(), out int dialogId)) return;
        SendPacket(new C_DialogClear { DialogId = dialogId }, (ushort)MsgId.C_DIALOG_CLEAR);
        Console.WriteLine($"[Send] 다이얼로그 언락 요청 (ID: {dialogId})");
    }

    // --- Achievement ---
    static void SendAchievementList()
    {
        SendPacket(new C_AchievementList(), (ushort)MsgId.C_ACHIEVEMENT_LIST);
        Console.WriteLine("[Send] 업적 목록 요청");
    }

    // --- World Event ---
    static void SendWorldEventInfo()
    {
        SendPacket(new C_WorldEventInfo(), (ushort)MsgId.C_WORLD_EVENT_INFO);
        Console.WriteLine("[Send] 월드 이벤트 정보 요청");
    }

    // ---- B. CPS 부스트 ----
    static void SubMenuCpsBoost()
    {
        Console.WriteLine("\n--- [ CPS 부스트 ] ---");
        Console.WriteLine(" [1] 부스트 목록 조회");
        Console.WriteLine(" [2] 부스트 구매 (ID 입력)");
        Console.WriteLine(" [ESC] 뒤로");
        Console.Write(" > ");
        var key = Console.ReadKey(intercept: true).Key;
        Console.WriteLine();
        switch (key)
        {
            case ConsoleKey.D1: SendCpsBoostList(); break;
            case ConsoleKey.D2: SendBuyCpsBoost(); break;
        }
    }

    // --- Manual Click ---
    static void SendManualClick(int clickCount)
    {
        var pkt = new C_ManualClick { ClickCount = clickCount };
        SendPacket(pkt, (ushort)MsgId.C_MANUAL_CLICK);
        Console.WriteLine($"[Send] 수동 클릭 요청 ({clickCount}회)");
    }

    static void SendManualClickCustom()
    {
        Console.Write(" 클릭 횟수 (1~999): ");
        if (int.TryParse(Console.ReadLine(), out int count))
        {
            SendManualClick(count);
        }
    }

    // --- CPS Boost ---
    static void SendCpsBoostList()
    {
        SendPacket(new C_CpsBoostList(), (ushort)MsgId.C_CPS_BOOST_LIST);
        Console.WriteLine("[Send] CPS 부스트 목록 요청");
    }

    static void SendBuyCpsBoost()
    {
        Console.WriteLine($" 현재 다이아: {_myDia} Dia");
        Console.Write(" 구매할 부스트 ID (8001~8007): ");
        if (!int.TryParse(Console.ReadLine(), out int boostId)) return;
        SendPacket(new C_BuyCpsBoost { BoostId = boostId }, (ushort)MsgId.C_BUY_CPS_BOOST);
        Console.WriteLine($"[Send] CPS 부스트 구매 요청 (ID: {boostId})");
    }

    // =========================================================
    // 패킷 송수신
    // =========================================================

    static void SendPacket(IMessage packet, ushort packetId)
    {
        if (!_isConnected) return;
        byte[] bodyBytes = packet.ToByteArray();
        ushort size = (ushort)(HEADER_SIZE + bodyBytes.Length);
        using (var ms = new MemoryStream())
        using (var bw = new BinaryWriter(ms))
        {
            bw.Write(size); bw.Write(packetId); bw.Write(bodyBytes);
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

    // =========================================================
    // 수신 핸들러
    // =========================================================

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
                if (login.Success) { _myPlayerId = login.PlayerUid; SendEnterGame(); }
                break;

            case MsgId.S_PLAYER_INFO:
                var info = S_PlayerInfo.Parser.ParseFrom(data);
                _myNickname = info.Nickname; _myPlayerId = info.PlayerUid; _myIconId = info.IconId;
                _myLevel = info.Level; _myExp = info.Exp; _myCredits = info.Credits;
                Console.WriteLine("\n[MyInfo] =======================================");
                Console.WriteLine($"  닉네임: {info.Nickname} (UID: {info.PlayerUid})");
                Console.WriteLine($"  프로필 아이콘: {info.IconId}");
                Console.WriteLine($"  재화: {info.Credits} Credits, {info.Dia} Dia");
                Console.WriteLine($"  위협도: {info.ThreatLevel}");
                Console.WriteLine($"  악명: Lv.{info.InfamyLevel} | 포인트: {info.InfamyPoints}pt");
                if (info.Skills.Count > 0)
                    Console.WriteLine($"  악명 스킬: [{string.Join(", ", info.Skills)}]");
                Console.WriteLine($"  레벨: {info.Level} (Exp: {info.Exp})");
                Console.WriteLine($"  스펙: CPU Lv.{info.CpuLevel} | RAM Lv.{info.RamLevel} | Net Lv.{info.NetworkLevel}");
                if (info.DialogUnlockFlag.Count > 0)
                {
                    var unlocked = new System.Collections.Generic.List<string>();
                    var locked = new System.Collections.Generic.List<string>();
                    foreach (var flag in info.DialogUnlockFlag)
                    {
                        string label = $"{flag.DialogId}";
                        if (flag.Unlocked) unlocked.Add(label);
                        else locked.Add(label);
                    }
                    Console.WriteLine($"  다이얼로그 언락: [{string.Join(", ", unlocked)}] / 잠김: [{string.Join(", ", locked)}]");
                }
                Console.WriteLine("================================================");
                break;

            case MsgId.S_UPGRADE_HARDWARE:
                var upgrade = S_UpgradeHardware.Parser.ParseFrom(data);
                Console.WriteLine(upgrade.Success ? $"[Upgrade] Lv.{upgrade.NewLevel}" : $"[Upgrade] 실패: {upgrade.Message}");
                break;

            // Room
            case MsgId.S_ROOM_LIST:
                var roomList = S_RoomList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Room List] {roomList.Rooms.Count}개");
                foreach (var r in roomList.Rooms) Console.WriteLine($"  - [{r.RoomId}] {r.Title}");
                break;
            case MsgId.S_CREATE_ROOM: Console.WriteLine(S_CreateRoom.Parser.ParseFrom(data).Success ? "[Room] 생성 성공" : "[Room] 생성 실패"); break;
            case MsgId.S_ENTER_ROOM: Console.WriteLine(S_EnterRoom.Parser.ParseFrom(data).Success ? "[Room] 입장 성공" : "[Room] 입장 실패"); break;
            case MsgId.S_LEAVE_ROOM: Console.WriteLine(S_LeaveRoom.Parser.ParseFrom(data).Success ? "[Room] 퇴장 성공" : "[Room] 퇴장 실패"); break;
            case MsgId.S_SPAWN_USER:
                var spawn = S_SpawnUser.Parser.ParseFrom(data);
                string infamyBadge = spawn.InfamyLevel > 0 ? $"[I:{spawn.InfamyLevel}]" : "";
                Console.WriteLine($"[Spawn] {infamyBadge}{spawn.Nickname} 입장");
                break;
            case MsgId.S_DESPAWN_USER: Console.WriteLine($"[Despawn] UID {S_DespawnUser.Parser.ParseFrom(data).PlayerUid} 퇴장"); break;

            // Chat
            case MsgId.S_CHAT:
                var chat = S_Chat.Parser.ParseFrom(data);
                string chatBadge = chat.InfamyLevel > 0 ? $"[I:{chat.InfamyLevel}] " : "";
                Console.WriteLine($"[Chat] {chatBadge}{chat.Nickname}: {chat.Message}");
                break;
            case MsgId.S_NOTICE: Console.WriteLine($"[Notice] {S_Notice.Parser.ParseFrom(data).NoticeText}"); break;

            // Crew
            case MsgId.S_CREATE_CREW: Console.WriteLine(S_CreateCrew.Parser.ParseFrom(data).Success ? "[Crew] 생성 성공" : "[Crew] 생성 실패"); break;
            case MsgId.S_CREW_LIST:
                var crewList = S_CrewList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew List] {crewList.Crews.Count}개");
                foreach (var c in crewList.Crews) Console.WriteLine($"  - [{c.CrewId}] {c.Name} | 리더: {c.MasterName} ({c.MemberCount}/{c.MaxMemberCount}명)");
                break;
            case MsgId.S_JOIN_CREW_REQ:
                var joinReq = S_JoinCrewReq.Parser.ParseFrom(data);
                Console.WriteLine(joinReq.Success ? "[Crew] 가입 신청 완료" : $"[Crew] 가입 신청 실패: {joinReq.Message}");
                break;
            case MsgId.S_JOIN_CREW_ACCEPT:
                var joinAccept = S_JoinCrewAccept.Parser.ParseFrom(data);
                Console.WriteLine(joinAccept.Success ? $"[Crew] 가입 승인 완료: {joinAccept.TargetNickname}" : "[Crew] 가입 승인 실패");
                break;
            case MsgId.S_LEAVE_CREW: Console.WriteLine(S_LeaveCrew.Parser.ParseFrom(data).Success ? "[Crew] 탈퇴 완료" : "[Crew] 탈퇴 실패"); break;
            case MsgId.S_KICK_CREW_MEMBER: Console.WriteLine(S_KickCrewMember.Parser.ParseFrom(data).Success ? "[Crew] 추방 완료" : "[Crew] 추방 실패"); break;
            case MsgId.S_CREW_MEMBER_LIST:
                var memberList = S_CrewMemberList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew Members] {memberList.Members.Count}명");
                foreach (var m in memberList.Members)
                    Console.WriteLine($"  - {m.Nickname} (UID:{m.PlayerUid}) Role:{m.Role}");
                break;
            case MsgId.S_CREW_DONATE:
                var donate = S_CrewDonate.Parser.ParseFrom(data);
                if (donate.Success)
                    Console.WriteLine($"[Crew] {donate.Message} | 크루 Lv.{donate.CrewLevel} (EXP: {donate.CrewExp})");
                else
                    Console.WriteLine($"[Crew] 기부 실패: {donate.Message}");
                break;
            case MsgId.S_CREW_INFO:
                var crewInfo = S_CrewInfo.Parser.ParseFrom(data);
                Console.WriteLine($"\n[CrewInfo] =============================");
                Console.WriteLine($"  이름: {crewInfo.Name} (ID: {crewInfo.CrewId})");
                Console.WriteLine($"  리더: {crewInfo.MasterName}");
                Console.WriteLine($"  레벨: Lv.{crewInfo.CrewLevel} (EXP: {crewInfo.CrewExp}/{crewInfo.ExpToNext})");
                Console.WriteLine($"  인원: {crewInfo.MemberCount}/{crewInfo.MaxMemberCount}");
                Console.WriteLine($"  총 기부: {crewInfo.TotalDonations}");
                Console.WriteLine($"  공지: {crewInfo.Notice}");
                if (crewInfo.Buffs != null)
                {
                    Console.WriteLine($"  [버프] 해킹속도 +{crewInfo.Buffs.HackingSpeedBonus:P1}");
                    Console.WriteLine($"         CPS +{crewInfo.Buffs.CpsBonus:P1}");
                    Console.WriteLine($"         크레딧 +{crewInfo.Buffs.CreditBonus:P1}");
                    Console.WriteLine($"         드랍률 +{crewInfo.Buffs.DropRateBonus:P1}");
                }
                Console.WriteLine($"====================================");
                break;
            case MsgId.S_CREW_RANKING:
                var ranking = S_CrewRanking.Parser.ParseFrom(data);
                Console.WriteLine($"\n[CrewRanking] 전체 {ranking.Rankings.Count}개");
                foreach (var r in ranking.Rankings)
                    Console.WriteLine($"  #{r.Rank} [{r.CrewId}] {r.CrewName} Lv.{r.CrewLevel} ({r.MemberCount}명, 기부:{r.TotalDonations})");
                break;
            case MsgId.S_UPDATE_CREW_NOTICE:
                var noticeRes = S_UpdateCrewNotice.Parser.ParseFrom(data);
                Console.WriteLine(noticeRes.Success ? "[Crew] 공지 수정 완료" : $"[Crew] 공지 수정 실패: {noticeRes.Message}");
                break;
            case MsgId.S_CHANGE_CREW_ROLE:
                var roleRes = S_ChangeCrewRole.Parser.ParseFrom(data);
                Console.WriteLine(roleRes.Success ? "[Crew] 역할 변경 완료" : $"[Crew] 역할 변경 실패: {roleRes.Message}");
                break;
            case MsgId.S_CREW_PENDING_LIST:
                var pendingList = S_CrewPendingList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Crew 가입 신청 목록] {pendingList.PendingList.Count}명");
                foreach (var p in pendingList.PendingList)
                    Console.WriteLine($"  - UID:{p.PlayerUid} | {p.Nickname} | Lv.{p.Level} | 악명:{p.InfamyLevel}");
                break;

            // MegaCorp
            case MsgId.S_ENTER_MEGACORP:
                var em = S_EnterMegaCorp.Parser.ParseFrom(data);
                Console.WriteLine(em.Success ? $"[MegaCorp] 입장: {em.StageName}" : $"[MegaCorp] 실패: {em.Message}");
                break;
            case MsgId.S_CLEAR_MEGACORP:
                var cm = S_ClearMegaCorp.Parser.ParseFrom(data);
                Console.WriteLine(cm.Success ? $"[MegaCorp] 클리어! 보상: {cm.RewardCredit}G" : $"[MegaCorp] 실패: {cm.Message}");
                break;
            case MsgId.S_MEGACORP_INFO:
                var mi = S_MegaCorpInfo.Parser.ParseFrom(data);
                Console.WriteLine($"[MegaCorp] 현재 스테이지: {mi.CurrentStageId}");
                break;
            case MsgId.S_FAIL_MEGACORP:
                var fm = S_FailMegaCorp.Parser.ParseFrom(data);
                Console.WriteLine(fm.Success ? "[MegaCorp] 전투 중단됨" : $"[MegaCorp] 중단 실패: {fm.Message}");
                break;

            // Tool
            case MsgId.S_TOOL_LIST:
                var tl = S_ToolList.Parser.ParseFrom(data);
                Console.WriteLine($"[Tool] 보유 {tl.Tools.Count}개");
                foreach (var t in tl.Tools)
                    Console.WriteLine($"  - [{t.ToolId}] {(t.IsEquipped ? "<장착>" : "")}");
                break;
            case MsgId.S_BUY_TOOL:
                var bt = S_BuyTool.Parser.ParseFrom(data);
                Console.WriteLine(bt.Success ? "[Tool] 구매 성공" : $"[Tool] 구매 실패: {bt.Message}");
                break;
            case MsgId.S_EQUIP_TOOL:
                var et = S_EquipTool.Parser.ParseFrom(data);
                Console.WriteLine(et.Success ? "[Tool] 장착 성공" : $"[Tool] 장착 실패: {et.Message}");
                break;
            case MsgId.S_UNEQUIP_TOOL:
                var ut = S_UnequipTool.Parser.ParseFrom(data);
                Console.WriteLine(ut.Success ? "[Tool] 해제 성공" : $"[Tool] 해제 실패: {ut.Message}");
                break;

            // Infamy
            case MsgId.S_FORMAT:
                var fmt = S_Format.Parser.ParseFrom(data);
                if (fmt.Success)
                {
                    Console.WriteLine("\n[Format] 신분 세탁 완료!");
                    Console.WriteLine($"  새 악명 레벨: {fmt.NewInfamyLevel}");
                    Console.WriteLine($"  획득 포인트: {fmt.EarnedPoints} (총 {fmt.TotalPoints})");
                    Console.WriteLine($"  {fmt.Message}");
                }
                else
                {
                    Console.WriteLine($"[Format] 실패: {fmt.Message}");
                }
                break;
            case MsgId.S_BUY_SKILL:
                var skill = S_BuySkill.Parser.ParseFrom(data);
                Console.WriteLine(skill.Success
                    ? $"[Skill] 구매 성공! 남은 포인트: {skill.RemainPoints}"
                    : $"[Skill] 구매 실패: {skill.Message}");
                break;

            // Daily Dungeon
            case MsgId.S_DAILY_DUNGEON_INFO:
                var di = S_DailyDungeonInfo.Parser.ParseFrom(data);
                Console.WriteLine("\n[DailyDungeon] 남은 클리어 횟수");
                Console.WriteLine($"  크레딧 던전: {di.CreditClearsLeft}/{di.MaxClears}");
                Console.WriteLine($"  툴 던전:     {di.ToolClearsLeft}/{di.MaxClears}");
                break;
            case MsgId.S_ENTER_DAILY_DUNGEON:
                var ed = S_EnterDailyDungeon.Parser.ParseFrom(data);
                if (ed.Success)
                {
                    string typeName = ed.DungeonType == 1 ? "크레딧" : "툴";
                    string[] diffNames = { "쉬움", "보통", "어려움", "극악" };
                    string diffName = ed.Difficulty >= 0 && ed.Difficulty < diffNames.Length ? diffNames[ed.Difficulty] : "???";
                    Console.WriteLine($"[DailyDungeon] {typeName} 던전 입장 ({diffName})");
                }
                else
                {
                    Console.WriteLine($"[DailyDungeon] 입장 실패: {ed.Message}");
                }
                break;
            case MsgId.S_CLEAR_DAILY_DUNGEON:
                var cd = S_ClearDailyDungeon.Parser.ParseFrom(data);
                if (cd.Success)
                {
                    Console.WriteLine("\n[DailyDungeon] 클리어!");
                    if (cd.RewardCredit > 0)
                        Console.WriteLine($"  보상 크레딧: {cd.RewardCredit}");
                    if (cd.RewardTools.Count > 0)
                        Console.WriteLine($"  획득 툴: [{string.Join(", ", cd.RewardTools)}]");
                    Console.WriteLine($"  남은 횟수: {cd.RemainingClears}");
                }
                else
                {
                    Console.WriteLine($"[DailyDungeon] 클리어 실패: {cd.Message}");
                }
                break;

            // World Event
            case MsgId.S_WORLD_EVENT_INFO:
                var wei = S_WorldEventInfo.Parser.ParseFrom(data);
                if (wei.ActiveEvents.Count == 0)
                {
                    Console.WriteLine("\n[WorldEvent] 현재 활성 이벤트 없음");
                }
                else
                {
                    Console.WriteLine($"\n[WorldEvent] 활성 이벤트 {wei.ActiveEvents.Count}개");
                    foreach (var ev in wei.ActiveEvents)
                    {
                        Console.WriteLine($"  [{ev.EventId}] {ev.EventName} (크레딧 {ev.CreditMultiplier}x, 드랍 {ev.DropRateMultiplier}x, 남은시간 {ev.RemainingSeconds}s)");
                        Console.WriteLine($"        {ev.Description}");
                    }
                }
                break;
            case MsgId.S_WORLD_EVENT_START:
                var wes = S_WorldEventStart.Parser.ParseFrom(data);
                Console.WriteLine($"\n{wes.AlertMessage}");
                if (wes.EventData != null)
                {
                    Console.WriteLine($"  이벤트: {wes.EventData.EventName} ({wes.EventData.RemainingSeconds}s)");
                    Console.WriteLine($"  크레딧 {wes.EventData.CreditMultiplier}x | 드랍 {wes.EventData.DropRateMultiplier}x");
                }
                break;
            case MsgId.S_WORLD_EVENT_END:
                var wee = S_WorldEventEnd.Parser.ParseFrom(data);
                Console.WriteLine($"\n[WorldEvent] 이벤트 종료: {wee.Message}");
                break;

            // Achievement
            case MsgId.S_ACHIEVEMENT_LIST:
                var achList = S_AchievementList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[Achievement] 전체 {achList.Achievements.Count}개");
                foreach (var a in achList.Achievements)
                {
                    string status = a.Completed ? "★완료" : $"{a.CurrentValue}/{a.TargetValue}";
                    Console.WriteLine($"  [{a.Id}] {a.Name} ({status}) - 보상: {a.RewardValue} {a.RewardType}");
                }
                break;
            case MsgId.S_ACHIEVEMENT_COMPLETE:
                var achComp = S_AchievementComplete.Parser.ParseFrom(data);
                Console.WriteLine($"\n★★★ [업적 달성!] {achComp.Name} ★★★");
                Console.WriteLine($"  {achComp.Description}");
                Console.WriteLine($"  보상: +{achComp.RewardValue} {achComp.RewardType}");
                break;

            // CPS Boost
            case MsgId.S_CPS_BOOST_LIST:
                var boostList = S_CpsBoostList.Parser.ParseFrom(data);
                Console.WriteLine($"\n[CPS 부스트] {boostList.Items.Count}종");
                Console.WriteLine($"  현재 다이아: {_myDia}");
                Console.WriteLine($"  {"ID",-6} {"이름",-20} {"시간",6} {"다이아",8} {"보너스",8}  설명");
                Console.WriteLine($"  {new string('-', 65)}");
                foreach (var b in boostList.Items)
                    Console.WriteLine($"  {b.Id,-6} {b.Label,-20} {b.Hours + "h",6} {b.DiaCost + "dia",8} {b.BonusPercent + "%",8}  {b.Description}");
                break;

            case MsgId.S_BUY_CPS_BOOST:
                var buyBoost = S_BuyCpsBoost.Parser.ParseFrom(data);
                if (buyBoost.Success)
                {
                    _myDia = (ulong)buyBoost.RemainDia;
                    _myCredits += (ulong)buyBoost.EarnedCredits;
                    Console.WriteLine($"\n[CPS 부스트] 구매 성공!");
                    Console.WriteLine($"  획득 크레딧: {buyBoost.EarnedCredits}");
                    Console.WriteLine($"  남은 다이아: {buyBoost.RemainDia}");
                    Console.WriteLine($"  메시지: {buyBoost.Message}");
                }
                else
                {
                    Console.WriteLine($"[CPS 부스트] 구매 실패: {buyBoost.Message}");
                }
                break;

            // Error
            case MsgId.S_ERROR:
                var err = S_Error.Parser.ParseFrom(data);
                Console.WriteLine($"[Error] {err.ErrorMsg} (Code: {err.ErrorCode})");
                break;

            case MsgId.S_CHANGE_NICKNAME:
                var changeNick = S_ChangeNickname.Parser.ParseFrom(data);
                if (changeNick.Success)
                {
                    Console.WriteLine($"\n[Account] 닉네임 변경 성공!");
                    Console.WriteLine($"  변경 전: {_myNickname} -> 변경 후: {changeNick.NewNickname}");
                    _myNickname = changeNick.NewNickname;
                }
                else
                {
                    Console.WriteLine($"[Account] 닉네임 변경 실패: {changeNick.Message}");
                }
                break;

            case MsgId.S_CHANGE_PROFILE_ICON:
                var iconRes = S_ChangeProfileIcon.Parser.ParseFrom(data);
                if (iconRes.Success)
                {
                    Console.WriteLine($"\n[Account] 프로필 아이콘 변경 성공!");
                    Console.WriteLine($"  변경 전: {_myIconId} -> 변경 후: {iconRes.IconId}");
                    _myIconId = iconRes.IconId;
                }
                else
                {
                    Console.WriteLine($"[Account] 프로필 아이콘 변경 실패: {iconRes.Message}");
                }
                break;

            case MsgId.S_TUTORIAL_CLEAR:
                var tc = S_TutorialClear.Parser.ParseFrom(data);
                if (tc.Success)
                    Console.WriteLine("[Tutorial] 튜토리얼 클리어! 레벨 1로 시작합니다.");
                else
                    Console.WriteLine("[Tutorial] 이미 튜토리얼을 완료했습니다.");
                break;

            case MsgId.S_DIALOG_CLEAR:
                var dlg = S_DialogClear.Parser.ParseFrom(data);
                Console.WriteLine(dlg.Success ? "[Dialog] 언락 성공!" : "[Dialog] 언락 실패");
                break;

            case MsgId.S_ENDING:
                var ending = S_Ending.Parser.ParseFrom(data);
                if (ending.Success)
                {
                    Console.WriteLine("\n========== 🎉 엔딩 달성! ==========");
                    Console.WriteLine($"  {ending.Message}");
                    Console.WriteLine("=====================================");
                }
                else
                {
                    Console.WriteLine($"[Ending] 엔딩 조건 미충족: {ending.Message}");
                }
                break;

            case MsgId.S_UPDATE_GOODS:
                var goods = S_UpdateGoods.Parser.ParseFrom(data);
                if (goods.IsDelta)
                {
                    _myCredits += goods.CurrentCredits;
                    _myExp += goods.CurrentExp;
                    _myLevel += goods.CurrentLevel;
                    //Console.WriteLine($"[Tick+] Credits: +{goods.CurrentCredits} (={_myCredits}) / Exp: +{goods.CurrentExp} (={_myExp}) / Lv.{_myLevel} (+{goods.CurrentLevel})");
                }
                else
                {
                    _myCredits = goods.CurrentCredits;
                    _myDia = goods.CurrentDia;
                    _myLevel = goods.CurrentLevel;
                    _myExp = goods.CurrentExp;
                    //Console.WriteLine($"[Sync] Credits: {goods.CurrentCredits} / Dia: {goods.CurrentDia} / Lv.{goods.CurrentLevel} / Exp: {goods.CurrentExp}");
                }
                break;

            // Manual Click
            case MsgId.S_MANUAL_CLICK:
                var manualClick = S_ManualClick.Parser.ParseFrom(data);
                if (manualClick.Success)
                {
                    Console.WriteLine("\n[ManualClick] 클릭 처리 완료!");
                    Console.WriteLine($"  처리된 클릭: {manualClick.ProcessedClicks}회");
                    Console.WriteLine($"  획득 크레딧: {manualClick.EarnedCredits}");
                    if (!string.IsNullOrEmpty(manualClick.Message))
                        Console.WriteLine($"  메시지: {manualClick.Message}");
                }
                else
                {
                    Console.WriteLine($"[ManualClick] 실패: {manualClick.Message}");
                }
                break;

            // Offline Reward
            case MsgId.S_DELETE_ACCOUNT:
                var deleteRes = S_DeleteAccount.Parser.ParseFrom(data);
                if (deleteRes.Success)
                {
                    Console.WriteLine("\n[계정 삭제] 성공 - 계정이 완전히 삭제되었습니다.");
                    _myPlayerId = 0;
                    _myNickname = "Unknown";
                    _myCredits = 0;
                    _myExp = 0;
                    _myLevel = 0;
                }
                else
                {
                    Console.WriteLine($"[계정 삭제] 실패: {deleteRes.Message}");
                }
                break;

            case MsgId.S_OFFLINE_REWARD:
                var offlineReward = S_OfflineReward.Parser.ParseFrom(data);
                if (offlineReward.OfflineSeconds > 0)
                {
                    Console.WriteLine("\n========== 오프라인 보상 ==========");
                    Console.WriteLine($"  오프라인 시간: {offlineReward.OfflineSeconds}초");
                    Console.WriteLine($"  획득 크레딧: {offlineReward.EarnedCredits}");
                    Console.WriteLine($"  사용된 CPS: {offlineReward.CpsUsed:F2}");
                    Console.WriteLine($"  효율: {offlineReward.Efficiency * 100:F1}%");
                    Console.WriteLine($"  메시지: {offlineReward.Message}");
                    Console.WriteLine("===================================");
                }
                break;

            default:
                Console.WriteLine($"[Recv] Unknown Packet ID: {id}");
                break;
        }
    }
}
