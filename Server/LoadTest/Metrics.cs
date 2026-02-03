using System.Collections.Concurrent;
using System.Diagnostics;

sealed class MetricsCollector
{
    int _connectSuccess, _connectFail, _activeConnections;
    int _totalPacketsSent, _totalPacketsRecv, _totalErrors;
    readonly ConcurrentBag<string> _errorMessages = new();
    readonly ConcurrentDictionary<string, ConcurrentBag<double>> _responseTimes = new();

    // TPS 측정용
    int _recentSent;
    long _lastTpsTick = Stopwatch.GetTimestamp();

    public int ActiveConnections => _activeConnections;
    public int TotalPacketsSent => _totalPacketsSent;

    public void RecordConnection(bool success)
    {
        if (success)
        {
            Interlocked.Increment(ref _connectSuccess);
            Interlocked.Increment(ref _activeConnections);
        }
        else
        {
            Interlocked.Increment(ref _connectFail);
        }
    }

    public void RecordDisconnect() => Interlocked.Decrement(ref _activeConnections);

    public void RecordPacketSent()
    {
        Interlocked.Increment(ref _totalPacketsSent);
        Interlocked.Increment(ref _recentSent);
    }

    public void RecordPacketReceived() => Interlocked.Increment(ref _totalPacketsRecv);

    public void RecordResponseTime(string action, double ms)
    {
        _responseTimes.GetOrAdd(action, _ => new ConcurrentBag<double>()).Add(ms);
    }

    public void RecordError(string msg)
    {
        Interlocked.Increment(ref _totalErrors);
        if (_errorMessages.Count < 50) _errorMessages.Add(msg);
    }

    public double GetRecentTps()
    {
        int sent = Interlocked.Exchange(ref _recentSent, 0);
        long now = Stopwatch.GetTimestamp();
        long prev = Interlocked.Exchange(ref _lastTpsTick, now);
        double elapsed = (double)(now - prev) / Stopwatch.Frequency;
        return elapsed > 0 ? sent / elapsed : 0;
    }

    public void PrintCurrentStats(int targetClients, double elapsedSec)
    {
        double tps = GetRecentTps();
        var (avgMs, p95Ms) = GetOverallLatency();
        Console.Write(
            $"\r[{elapsedSec:F0}s] Connected: {_activeConnections}/{targetClients}" +
            $" | TPS: {tps:F0}" +
            $" | Avg: {avgMs:F1}ms" +
            $" | P95: {p95Ms:F1}ms" +
            $" | Errors: {_totalErrors}        ");
    }

    public void PrintFinalReport(int targetClients, int durationSeconds)
    {
        Console.WriteLine();
        Console.WriteLine();
        Console.WriteLine("========== Load Test Report ==========");
        Console.WriteLine($"Duration:      {durationSeconds}s");
        Console.WriteLine($"Total Clients: {targetClients}");
        Console.WriteLine($"Packets Sent:  {_totalPacketsSent:N0}");
        Console.WriteLine($"Packets Recv:  {_totalPacketsRecv:N0}");
        Console.WriteLine();

        Console.WriteLine("Connections:");
        Console.WriteLine($"  Success: {_connectSuccess} | Failed: {_connectFail}");
        Console.WriteLine();

        Console.WriteLine("Response Times (ms):");
        Console.WriteLine($"  {"Action",-16} {"avg",8} {"p95",8} {"p99",8} {"min",8} {"max",8} {"count",8}");
        Console.WriteLine($"  {new string('-', 64)}");

        foreach (var (action, times) in _responseTimes.OrderBy(x => x.Key))
        {
            var sorted = times.ToList();
            if (sorted.Count == 0) continue;
            sorted.Sort();

            double avg = sorted.Average();
            double p95 = Percentile(sorted, 95);
            double p99 = Percentile(sorted, 99);
            double min = sorted[0];
            double max = sorted[^1];

            Console.WriteLine(
                $"  {action,-16} {avg,8:F1} {p95,8:F1} {p99,8:F1} {min,8:F1} {max,8:F1} {sorted.Count,8}");
        }

        Console.WriteLine();
        var (overallAvg, overallP95) = GetOverallLatency();
        Console.WriteLine($"  {"Overall",-16} {overallAvg,8:F1} {overallP95,8:F1}");

        Console.WriteLine();
        double avgTps = durationSeconds > 0 ? (double)_totalPacketsSent / durationSeconds : 0;
        Console.WriteLine($"Throughput:");
        Console.WriteLine($"  Avg TPS: {avgTps:F1}");

        Console.WriteLine();
        double errorRate = _totalPacketsSent > 0 ? (double)_totalErrors / _totalPacketsSent * 100 : 0;
        Console.WriteLine($"Errors: {_totalErrors} ({errorRate:F2}%)");

        if (!_errorMessages.IsEmpty)
        {
            Console.WriteLine("  Recent errors:");
            foreach (var err in _errorMessages.Take(10))
                Console.WriteLine($"    - {err}");
        }

        Console.WriteLine("=======================================");
    }

    (double avg, double p95) GetOverallLatency()
    {
        var all = new List<double>();
        foreach (var kvp in _responseTimes)
            all.AddRange(kvp.Value);
        if (all.Count == 0) return (0, 0);
        all.Sort();
        return (all.Average(), Percentile(all, 95));
    }

    static double Percentile(List<double> sorted, int pct)
    {
        if (sorted.Count == 0) return 0;
        int idx = (int)Math.Ceiling(pct / 100.0 * sorted.Count) - 1;
        return sorted[Math.Clamp(idx, 0, sorted.Count - 1)];
    }
}
