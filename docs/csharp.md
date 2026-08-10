# C API와 C# SDK

## 구조

```text
C# application
  -> MAKRTI.Client.dll
    -> P/Invoke stable C ABI
      -> makrti_c.dll / libmakrti_c.so
        -> C++ core and ITransport
```

C ABI는 opaque handle, 명시적인 result code와 C callback만 외부에 노출합니다. C++
exception은 ABI 밖으로 전달하지 않고 `makrti_last_error_message()`로 변환합니다.
VR-Link 또는 MAK RTI SDK에 대한 링크 종속성은 없습니다.

## C# 사용 예

```csharp
using MakRti;

using var client = Client.CreateMock("config/makrti_client.mock.xml");
client.Connect();

using var events = client.SubscribeWeaponFire(fire =>
    Console.WriteLine($"{fire.EventId}: {fire.WeaponType}"));

client.SendWeaponFire(new WeaponFire(101, 202, 1, "TrainingMissile"));
```

NuGet package는 `net8.0`과 `net10.0` managed assembly, `win-x64` DLL과 `linux-x64`
SO를 포함합니다. 현재 native runtime은 x64 전용이며 Rocky Linux 9에서 검증합니다.

## 수명과 callback

- `Client`와 subscription은 `IDisposable`이므로 `using`으로 종료합니다.
- unmanaged callback delegate는 subscription이 살아 있는 동안 managed code가 보관합니다.
- callback에서 발생한 예외는 native boundary를 넘지 않고 `Client.CallbackError`로 전달합니다.
- MAK RTI direct adapter가 추가되면 RTI callback thread 정책을 별도로 문서화합니다.

## 테스트

`tests/dotnet`은 project reference를 사용해 C ABI 전체 lifecycle을 검사합니다.
`tests/nuget-consumer`는 project reference 없이 생성된 `.nupkg`만 복원하여 두 운영체제에서
native runtime 선택과 메시지 callback을 검사합니다.
