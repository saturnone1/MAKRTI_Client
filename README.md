# MAKRTI Client

[한국어](README.ko.md) · **English**

[![Cross-platform build](https://github.com/saturnone1/MAKRTI_Client/actions/workflows/windows.yml/badge.svg)](https://github.com/saturnone1/MAKRTI_Client/actions/workflows/windows.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](https://isocpp.org/)

A C++17 / C# HLA client skeleton targeting MAK RTI 4.6.1 and IEEE 1516-2000 (SISO DLC). The FDD and client bindings are managed as XML, and validated typed messages and codecs are generated from them.

The current implementation is a vendor-neutral core that builds without any commercial SDK, plus an in-process Mock transport. The MAK RTI direct adapter will be added as a separate target only after checking the real 4.6.1 SDK headers, libraries, examples and ABI. **It does not depend on VR-Link.**

## Features

- Cross-validation of IEEE 1516-2000 FDD and client bindings
- Deterministic generation of C++ messages, object/interaction bindings and the HLA codec
- Typed object register/update and interaction send/subscribe API
- Thread-safe Mock transport with RAII subscriptions
- Configuration priority: XML profile → environment variables → C++ options
- Static and shared C++ libraries for Windows x64 and Rocky Linux 9 x64
- C API that never lets exceptions cross the ABI boundary, and a C# P/Invoke SDK
- NuGet package with `net8.0`/`net10.0` and `win-x64`/`linux-x64` runtimes
- Windows PowerShell and Linux shell builds, Docker verification, cross-platform CI

## Architecture

```mermaid
flowchart LR
    FDD[FDD XML] --> V[Validator / Generator]
    B[Client bindings XML] --> V
    V --> G[Generated C++ messages / codec]
    A[Application] --> C[MAKRTI Client API]
    G --> C
    C --> T[ITransport]
    T --> M[Mock transport]
    T -. added after SDK verification .-> R[MAK RTI 4.6.1 adapter]
    L[MAK Data Logger] -. external federate .-> R
```

## Quick start

Windows needs CMake 3.24+, Python 3, MSVC with C++17 and the .NET 10 SDK.

```powershell
./build.ps1 -Doctor
./build.ps1 -Generate
./build.ps1 -Configuration Debug -Test
./build/windows/Debug/makrti-cli.exe demo ./config/makrti_client.mock.xml
./build.ps1 -Configuration Release -Test -Package
./tools/test-rocky9.ps1
./tools/package-nuget.ps1
```

On Rocky Linux 9, `./build.sh --doctor --clean --test --package` runs the same checks without Docker.

| Artifact | Contents |
|---|---|
| `makrti-client-Release.zip` | Windows x64 C++ static/shared libraries and C ABI DLL |
| `makrti-client-rocky9-x64.tar.gz` | Rocky Linux 9 x64 C++ static/shared libraries and C ABI SO |
| `MAKRTI.Client.0.2.0.nupkg` | C# SDK with Windows/Linux x64 native runtimes |

To change messages, edit [Simulation.xml](definitions/fom/Simulation.xml) and [client-bindings.xml](definitions/bindings/client-bindings.xml), then run `./build.ps1 -Generate`. Never hand-edit `generated/`.

## API example

```cpp
#include <makrti/makrti.hpp>

auto config = makrti::load_configuration("config/makrti_client.mock.xml");
makrti::Client client(std::move(config), makrti::make_mock_transport());
client.connect();

auto received = client.subscribe_interactions<makrti::generated::WeaponFire>(
    [](const auto& fire) { /* use fire */ });
client.send(makrti::generated::WeaponFire{101, 202, 1, "TrainingMissile"});
```

## Documentation (Korean)

[Design plan](MAKRTI_CLIENT_DESIGN_PLAN.md) · [Build and packaging](docs/build.md) · [C API and C# SDK](docs/csharp.md) · [Configuration](docs/configuration.md) · [FDD and code generation](docs/fom-authoring.md) · [Data Logger and container deployment](docs/deployment.md) · [MAK product guide](MAK_PRODUCT_GUIDE.md) · [Contributing](CONTRIBUTING.md)

## Requirements

CMake 3.24+, Python 3, a C++17 compiler (MSVC on Windows), .NET 10 SDK for the C# SDK, Docker for Rocky Linux verification on Windows.

## License and trademarks

The repository's own code is released under the [Apache License 2.0](LICENSE). MAK RTI, VR-Link, MAK Data Logger and their runtimes/licenses are **not** included. MAK product names may be trademarks of their owners; this project is not an official MAK Technologies distribution.
