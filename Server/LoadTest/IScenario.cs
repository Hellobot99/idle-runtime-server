interface IScenario
{
    Task RunAsync(VirtualClient client, CancellationToken ct);
}