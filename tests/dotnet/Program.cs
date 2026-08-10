using MakRti;

static void Expect(bool condition, string message)
{
    if (!condition) throw new InvalidOperationException(message);
}

if (args.Length != 1)
{
    Console.Error.WriteLine("Usage: MAKRTI.Client.Tests <mock-config.xml>");
    return 2;
}

try
{
    using var client = Client.CreateMock(Path.GetFullPath(args[0]));
    Expect(!client.IsConnected, "Managed client started connected");
    client.Connect();
    Expect(client.IsConnected, "Managed client did not connect");
    Expect(Client.NativeVersion == "0.2.0", "Native version mismatch");

    var discovered = 0;
    var updated = 0;
    var removed = 0;
    var interactions = 0;
    using var aircraftSubscription = client.SubscribeAircraft((@event, _, name, value) =>
    {
        Expect(name == "Managed-Aircraft", "Managed aircraft name mismatch");
        if (@event == ObjectEvent.Discovered) discovered++;
        if (@event == ObjectEvent.Updated)
        {
            updated++;
            Expect(value is { EntityId: 71, Callsign: "RAVEN-71" },
                   "Managed reflected value mismatch");
        }
        if (@event == ObjectEvent.Removed) removed++;
    });
    using var interactionSubscription = client.SubscribeWeaponFire(value =>
    {
        interactions++;
        Expect(value is { EventId: 7001, WeaponType: "TrainingMissile" },
               "Managed interaction mismatch");
    });

    var instance = client.RegisterAircraft("Managed-Aircraft");
    client.UpdateAircraft(instance, new Aircraft(71, 1, 2, 3, "RAVEN-71", EntityStatus.Active));
    client.SendWeaponFire(new WeaponFire(71, 72, 7001, "TrainingMissile"));
    client.DeleteAircraft(instance);
    Expect(discovered == 1 && updated == 1 && removed == 1,
           "Managed object lifecycle counts mismatch");
    Expect(interactions == 1, "Managed interaction count mismatch");

    try
    {
        var invalid = client.RegisterAircraft("Invalid-Aircraft");
        client.UpdateAircraft(invalid, new Aircraft(1, 0, 0, 0, "INVALID", (EntityStatus)99));
        throw new InvalidOperationException("Invalid managed enum was accepted");
    }
    catch (MakRtiException error)
    {
        Expect(error.ResultCode == 1, "Native invalid-argument mapping mismatch");
    }

    Console.WriteLine("[PASS] C# P/Invoke lifecycle, callbacks and errors");
    return 0;
}
catch (Exception error)
{
    Console.Error.WriteLine($"[FAIL] {error}");
    return 1;
}
