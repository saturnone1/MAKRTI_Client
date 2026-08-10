# MAKRTI Client

[![Windows build](https://github.com/saturnone1/MAKRTI_Client/actions/workflows/windows.yml/badge.svg)](https://github.com/saturnone1/MAKRTI_Client/actions/workflows/windows.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](https://isocpp.org/)

MAK RTI 4.6.1과 IEEE 1516-2000(SISO DLC)을 목표로 하는 C++17 HLA client 골격입니다.
FDD와 client bindings를 XML로 관리하고, 검증된 typed message 및 codec을 자동 생성합니다.

현재 구현은 상용 SDK 없이 빌드되는 vendor-neutral 코어와 in-process Mock transport입니다.
MAK RTI direct adapter는 실제 4.6.1 SDK의 header, library, example과 ABI를 확인한 뒤 별도
target으로 추가합니다. **VR-Link에는 종속되지 않습니다.**

## 현재 제공 범위

- IEEE 1516-2000 FDD와 client bindings 교차 검증
- C++ message, object/interaction binding, HLA codec 결정적 생성
- typed object register/update와 interaction send/subscribe API
- thread-safe Mock transport와 RAII subscription
- XML profile → 환경변수 → C++ option 설정 우선순위
- Windows x64 CMake/PowerShell 빌드, Doctor, 테스트, ZIP 패키징

```mermaid
flowchart LR
    FDD[FDD XML] --> V[Validator / Generator]
    B[Client bindings XML] --> V
    V --> G[Generated C++ messages / codec]
    A[Application] --> C[MAKRTI Client API]
    G --> C
    C --> T[ITransport]
    T --> M[Mock transport]
    T -. SDK 확인 후 별도 추가 .-> R[MAK RTI 4.6.1 adapter]
    L[MAK Data Logger] -. 외부 federate .-> R
```

## 빠른 시작

요구 도구는 Windows x64, CMake 3.24+, Python 3.10+, C++17 MSVC입니다.

```powershell
./build.ps1 -Doctor
./build.ps1 -Generate
./build.ps1 -Configuration Debug -Test
./build/windows/Debug/makrti-cli.exe demo ./config/makrti_client.mock.xml
./build.ps1 -Configuration Release -Test -Package
```

메시지를 바꾸려면 [Simulation.xml](definitions/fom/Simulation.xml)과
[client-bindings.xml](definitions/bindings/client-bindings.xml)을 수정한 뒤
`./build.ps1 -Generate`를 실행합니다. `generated/` 파일은 직접 편집하지 않습니다.

## API 예시

```cpp
#include <makrti/makrti.hpp>

auto config = makrti::load_configuration("config/makrti_client.mock.xml");
makrti::Client client(std::move(config), makrti::make_mock_transport());
client.connect();

auto received = client.subscribe_interactions<makrti::generated::WeaponFire>(
    [](const auto& fire) { /* use fire */ });
client.send(makrti::generated::WeaponFire{101, 202, 1, "TrainingMissile"});
```

## 문서

- [구현 설계](MAKRTI_CLIENT_DESIGN_PLAN.md)
- [빌드와 패키징](docs/build.md)
- [설정](docs/configuration.md)
- [FDD와 코드 생성](docs/fom-authoring.md)
- [Data Logger와 컨테이너 배포](docs/deployment.md)
- [MAK 제품 설명과 도입 판단](MAK_PRODUCT_GUIDE.md)
- [기여 방법](CONTRIBUTING.md)

## 상용 제품 및 라이선스

MAK RTI, VR-Link, MAK Data Logger 및 그 runtime/license는 이 저장소에 포함되지 않습니다.
MAK 제품명은 각 권리자의 상표일 수 있으며, 이 프로젝트는 MAK Technologies의 공식
배포물이 아닙니다. 저장소 자체 코드는 [Apache License 2.0](LICENSE)으로 배포됩니다.
