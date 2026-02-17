using GameClient.Network.Gen;

class LoginStormScenario : IScenario
{
    public async Task RunAsync(VirtualClient client, CancellationToken ct)
    {
        await client.SendAndWaitAsync(new C_EnterGame { PlayerUid = client.PlayerUid },
                VirtualClient.PKT_C_ENTER_GAME, VirtualClient.PKT_S_PLAYER_INFO, "EnterGame");
    }
}
