using MakRti;

if (args.Length != 1)
{
    Console.Error.WriteLine("Usage: MAKRTI.NuGet.Consumer <mock-config.xml>");
    return 2;
}

using var client = Client.CreateMock(Path.GetFullPath(args[0]));
client.Connect();
var count = 0;
using var subscription = client.SubscribeWeaponFire(message =>
{
    if (message.EventId == 1234) count++;
});
client.SendWeaponFire(new WeaponFire(1, 2, 1234, "NuGetSmoke"));
if (count != 1 || !client.IsConnected)
{
    Console.Error.WriteLine("[FAIL] NuGet consumer did not receive the interaction");
    return 1;
}
Console.WriteLine($"[PASS] NuGet consumer on {System.Runtime.InteropServices.RuntimeInformation.RuntimeIdentifier}");
return 0;
