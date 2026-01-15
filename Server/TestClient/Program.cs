using System;
using System.Net.Sockets;
using System.IO;
using Google.Protobuf;
using GameClient.Network.Gen;

class Program
{
    const int HEADER_SIZE = 4;

    static void Main(string[] args)
    {
        try
        {
            // 1. 서버 연결
            Console.WriteLine("[Client] Connecting to 127.0.0.1:7777...");
            TcpClient client = new TcpClient("127.0.0.1", 7777);
            NetworkStream stream = client.GetStream();
            Console.WriteLine("[Client] Connected!");

            // 2. 로그인 패킷 생성 (C_Login)
            C_Login loginPkt = new C_Login
            {
                UserId = "TestUser_01",
                Password = "password123"
            };

            // 3. 패킷 직렬화 및 헤더 부착 (Send)
            byte[] bodyBytes = loginPkt.ToByteArray();
            ushort size = (ushort)(HEADER_SIZE + bodyBytes.Length);
            ushort packetId = 1; // C_Login ID (서버와 맞춰야 함)

            // 메모리 스트림에 [Header + Body] 쓰기
            using (var ms = new MemoryStream())
            using (var bw = new BinaryWriter(ms))
            {
                bw.Write(size);      // Header: Size (2 bytes)
                bw.Write(packetId);  // Header: ID (2 bytes)
                bw.Write(bodyBytes); // Body

                byte[] sendBuffer = ms.ToArray();
                stream.Write(sendBuffer, 0, sendBuffer.Length);
            }
            Console.WriteLine($"[Client] Sent C_Login (Size: {size}, ID: {packetId})");

            // 4. 응답 대기 (Receive Loop)
            while (true)
            {
                // 헤더 읽기 (4바이트)
                byte[] headerBuffer = new byte[HEADER_SIZE];
                int bytesRead = stream.Read(headerBuffer, 0, HEADER_SIZE);
                if (bytesRead == 0) break;

                // 헤더 파싱
                ushort recvSize = BitConverter.ToUInt16(headerBuffer, 0);
                ushort recvId = BitConverter.ToUInt16(headerBuffer, 2);

                // 바디 읽기
                int bodySize = recvSize - HEADER_SIZE;
                byte[] bodyBuffer = new byte[bodySize];
                
                int totalRead = 0;
                while (totalRead < bodySize)
                {
                    int read = stream.Read(bodyBuffer, totalRead, bodySize - totalRead);
                    if (read == 0) break;
                    totalRead += read;
                }

                Console.WriteLine($"[Client] Received Packet! (Size: {recvSize}, ID: {recvId})");

                // ID에 따른 처리
                if (recvId == 2) // S_Login ID
                {
                    S_Login resPkt = S_Login.Parser.ParseFrom(bodyBuffer);
                    Console.WriteLine($"   -> Success: {resPkt.Success}");
                    Console.WriteLine($"   -> PlayerUid: {resPkt.PlayerUid}");
                    Console.WriteLine($"   -> Message: {resPkt.Message}");
                    break; // 테스트 완료 후 종료
                }
            }
            
            client.Close();
        }
        catch (Exception e)
        {
            Console.WriteLine($"Error: {e.Message}");
        }
    }
}