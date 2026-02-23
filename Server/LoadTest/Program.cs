using System.Diagnostics;

class Program
{
    static async Task<int> Main(string[] args)
    {
        string host = "127.0.0.1";
        int port = 7777;
        int clients = 100;
        int rampUp = 10;
        int duration = 60;
        string scenario = "normal";

        for (int i = 0; i < args.Length; i++)
        {
            switch (args[i])
            {
                case "--host" when i + 1 < args.Length: host = args[++i]; break;
                case "--port" when i + 1 < args.Length: port = int.Parse(args[++i]); break;
                case "--clients" when i + 1 < args.Length: clients = int.Parse(args[++i]); break;
                case "--ramp-up" when i + 1 < args.Length: rampUp = int.Parse(args[++i]); break;
                case "--duration" when i + 1 < args.Length: duration = int.Parse(args[++i]); break;
                case "--scenario" when i + 1 < args.Length: scenario = args[++i]; break;
                case "--help" or "-h":
                    PrintUsage();
                    return 0;
            }
        }

        Console.WriteLine("========== Load Test Config ==========");
        Console.WriteLine($"  Target:   {host}:{port}");
        Console.WriteLine($"  Clients:  {clients}");
        Console.WriteLine($"  Ramp-up:  {rampUp}s");
        Console.WriteLine($"  Duration: {duration}s");
        Console.WriteLine("=======================================");
        Console.WriteLine();

        var metrics = new MetricsCollector();
        using var cts = new CancellationTokenSource();

        Console.CancelKeyPress += (_, e) =>
        {
            e.Cancel = true;
            Console.WriteLine("\n[Stopping] Ctrl+C received, shutting down...");
            cts.Cancel();
        };

        IScenario scenarioObj = scenario switch
        {
            "login-storm" => new LoginStormScenario(),
            "social" => new SocialPlayScenario(),
            _ => new NormalPlayScenario()
        };

        var clientTasks = new List<Task>();
        double delayPerClient = clients > 1 ? (double)rampUp * 1000 / clients : 0;
        var sw = Stopwatch.StartNew();

        Console.WriteLine("[Starting] Launching virtual clients...");

        // 5초마다 실시간 통계 출력
        using var statsTimer = new Timer(_ =>
        {
            if (!cts.IsCancellationRequested)
                metrics.PrintCurrentStats(clients, sw.Elapsed.TotalSeconds);
        }, null, TimeSpan.FromSeconds(5), TimeSpan.FromSeconds(5));

        // Ramp-up: 점진적으로 클라이언트 접속
        for (int i = 0; i < clients; i++)
        {
            if (cts.IsCancellationRequested) break;

            var client = new VirtualClient(host, port, i, metrics, cts.Token, scenarioObj);
            clientTasks.Add(client.RunAsync());

            if (delayPerClient > 0)
            {
                try { await Task.Delay((int)delayPerClient, cts.Token); }
                catch (OperationCanceledException) { break; }
            }
        }

        Console.WriteLine($"\n[Running] All clients launched. Test running for {duration}s...");

        // duration 동안 대기
        try
        {
            await Task.Delay(TimeSpan.FromSeconds(duration), cts.Token);
        }
        catch (OperationCanceledException) { }

        // 종료
        Console.WriteLine("\n[Stopping] Shutting down all clients...");
        cts.Cancel();
        await Task.WhenAll(clientTasks).ContinueWith(_ => { });

        // 최종 리포트
        metrics.PrintFinalReport(clients, duration);

        return 0;
    }

    static void PrintUsage()
    {
        Console.WriteLine("Usage: dotnet run -- [options]");
        Console.WriteLine();
        Console.WriteLine("Options:");
        Console.WriteLine("  --host <ip>        Server IP address (default: 127.0.0.1)");
        Console.WriteLine("  --port <port>      Server port (default: 7777)");
        Console.WriteLine("  --clients <n>      Number of virtual clients (default: 100)");
        Console.WriteLine("  --ramp-up <sec>    Ramp-up time in seconds (default: 10)");
        Console.WriteLine("  --duration <sec>   Test duration in seconds (default: 60)");
        Console.WriteLine("  --help, -h         Show this help");
        Console.WriteLine();
        Console.WriteLine("Examples:");
        Console.WriteLine("  dotnet run -- --clients 50 --duration 30");
        Console.WriteLine("  dotnet run -- --host 10.0.1.5 --port 7777 --clients 500 --ramp-up 30 --duration 120");
    }
}
