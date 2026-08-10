# 빌드와 패키징

## 요구 환경

- Windows x64
- Visual Studio C++17 toolset
- CMake 3.24 이상
- Python 3.10 이상

`build.ps1`은 PATH의 CMake를 먼저 사용하고, 없으면 Visual Studio에 포함된 CMake를
찾습니다. MAK RTI는 현재 Mock-only 빌드에 필요하지 않습니다.

```powershell
./build.ps1 -Doctor
./build.ps1 -Generate
./build.ps1 -Configuration Debug -Test
./build.ps1 -Configuration Release -Test -Package
```

`-Doctor` 결과는 `artifacts/BUILD-DOCTOR.json`에도 저장됩니다. MAK RTI가 설치되지 않은
경우 경고만 표시하며 Mock 빌드는 계속 사용할 수 있습니다.

패키지는 `artifacts/makrti-client-Release.zip`에 생성되고, 설치된 header/library/FDD/
config와 각 파일의 SHA-256을 담은 `manifest.json`을 포함합니다.

## CMake 소비자

설치 prefix를 `CMAKE_PREFIX_PATH`에 추가한 뒤 다음과 같이 연결합니다.

```cmake
find_package(MakRtiClient CONFIG REQUIRED)
target_link_libraries(my_federate PRIVATE MakRtiClient::makrti_client)
```

저장소의 `tests/consumer`는 설치된 package config와 static library를 별도 CMake
프로젝트에서 찾고 링크하는 smoke test입니다.

## MAK RTI adapter 추가 조건

MAK RTI 4.6.1 설치본에서 아래 항목을 확인하기 전에는 vendor adapter를 활성화하지 않습니다.

- IEEE 1516-2000 SISO DLC header와 정확한 namespace
- x64 library 이름과 Debug/Release runtime 조합
- 지원 MSVC toolset 및 ABI
- create/join/resign example
- RID, `rtiexec`, license 검색 규칙

확인된 adapter는 코어와 분리된 CMake target으로 만들고 상용 binary는 저장소나 공개
패키지에 포함하지 않습니다.
