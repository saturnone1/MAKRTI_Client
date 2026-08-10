using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace MakRti;

internal enum NativeResult
{
    Ok = 0,
    InvalidArgument = 1,
    ConfigurationError = 2,
    ContractError = 3,
    TransportError = 4,
    EncodingError = 5,
    InternalError = 100,
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeAircraft
{
    internal int EntityId;
    internal double PositionX;
    internal double PositionY;
    internal double PositionZ;
    internal IntPtr Callsign;
    internal int Status;
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeWeaponFire
{
    internal int ShooterId;
    internal int TargetId;
    internal long EventId;
    internal IntPtr WeaponType;
}

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate void NativeAircraftCallback(
    IntPtr context, ObjectEvent @event, ulong handle, IntPtr instanceName, IntPtr value);

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate void NativeWeaponFireCallback(IntPtr context, IntPtr value);

internal sealed class ClientHandle : SafeHandleZeroOrMinusOneIsInvalid
{
    private ClientHandle() : base(true) { }

    protected override bool ReleaseHandle()
    {
        NativeMethods.ClientDestroy(handle);
        return true;
    }
}

internal sealed class SubscriptionHandle : SafeHandleZeroOrMinusOneIsInvalid
{
    private SubscriptionHandle() : base(true) { }

    protected override bool ReleaseHandle()
    {
        NativeMethods.SubscriptionDestroy(handle);
        return true;
    }
}

internal static class NativeMethods
{
    private const string Library = "makrti_c";

    [DllImport(Library, EntryPoint = "makrti_version", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Version();

    [DllImport(Library, EntryPoint = "makrti_last_error_message", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr LastErrorMessage();

    [DllImport(Library, EntryPoint = "makrti_client_create_mock", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientCreateMock(IntPtr configurationPath, out ClientHandle client);

    [DllImport(Library, EntryPoint = "makrti_client_destroy", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClientDestroy(IntPtr client);

    [DllImport(Library, EntryPoint = "makrti_client_connect", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientConnect(ClientHandle client);

    [DllImport(Library, EntryPoint = "makrti_client_disconnect", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void ClientDisconnect(ClientHandle client);

    [DllImport(Library, EntryPoint = "makrti_client_is_connected", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ClientIsConnected(ClientHandle client);

    [DllImport(Library, EntryPoint = "makrti_client_register_aircraft", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientRegisterAircraft(
        ClientHandle client, IntPtr instanceName, out ulong objectHandle);

    [DllImport(Library, EntryPoint = "makrti_client_update_aircraft", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientUpdateAircraft(
        ClientHandle client, ulong objectHandle, IntPtr instanceName, in NativeAircraft value);

    [DllImport(Library, EntryPoint = "makrti_client_delete_aircraft", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientDeleteAircraft(
        ClientHandle client, ulong objectHandle, IntPtr instanceName);

    [DllImport(Library, EntryPoint = "makrti_client_send_weapon_fire", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientSendWeaponFire(
        ClientHandle client, in NativeWeaponFire value);

    [DllImport(Library, EntryPoint = "makrti_client_subscribe_aircraft", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientSubscribeAircraft(
        ClientHandle client, NativeAircraftCallback callback, IntPtr context,
        out SubscriptionHandle subscription);

    [DllImport(Library, EntryPoint = "makrti_client_subscribe_weapon_fire", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeResult ClientSubscribeWeaponFire(
        ClientHandle client, NativeWeaponFireCallback callback, IntPtr context,
        out SubscriptionHandle subscription);

    [DllImport(Library, EntryPoint = "makrti_subscription_destroy", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SubscriptionDestroy(IntPtr subscription);
}
