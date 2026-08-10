# MAKRTI Client 설계 계획

## 1. 확정 기준

- RTI 제품: MAK RTI 4.6.1
- HLA 표준: IEEE 1516-2000
- C++ API: SISO Dynamic Link Compatible(DLC) API
- 구현 언어: C++17 core/C ABI, C# P/Invoke SDK
- 플랫폼: Windows x64, Rocky Linux 9 x64
- 기본 실행 방식: RTI Executive(`rtiexec`) 사용
- 메시지 계약: IEEE 1516-2000 FDD XML
- 운영 transport: MAK RTI 4.6.1 직접 연동(설치 SDK 확인 후 별도 adapter로 구현)
- 개발·시험 transport: SDK 종속성이 없는 Mock
- VR-Link와 MAK Data Logger: 도입 미정인 외부 제품, 코드 dependency로 추가하지 않음
- MAK 설치 파일, runtime 및 license: Git 저장소에 포함하지 않음

이 문서에서 `IEEE 1516`은 IEEE 1516-2010(HLA Evolved)이 아니라
IEEE 1516-2000과 SISO DLC C++ API를 의미한다.

## 2. 설계 목표

1. FDD XML을 수정한 뒤 한 명령으로 검증, 코드 생성, 빌드할 수 있어야 한다.
2. 실행 환경 설정과 federation 메시지 계약을 분리한다.
3. 생성된 HLA handle 및 encode/decode 코드를 직접 편집하지 않는다.
4. MAK RTI가 설치되지 않은 개발 환경에서도 Mock transport로 단위 테스트할 수 있어야 한다.
5. MAK RTI 4.6.1 설치 환경에서는 별도 direct adapter로 실제 `rtiexec` 통합 테스트를 제공한다.
6. HLA의 Object와 Interaction 의미를 유지하면서 반복적인 저수준 작업을 감춘다.

## 3. 저장소 구조

```text
MAKRTI_Client/
├─ README.md
├─ CMakeLists.txt
├─ CMakePresets.json
├─ build.ps1 / build.sh
│
├─ definitions/
│  ├─ fom/
│  │  └─ Simulation.xml
│  └─ bindings/
│     └─ client-bindings.xml
│
├─ config/
│  ├─ makrti_client.mock.xml
│  ├─ makrti_client.local.xml
│  ├─ makrti_client.remote.xml
│  └─ rid/
│     └─ rid.mtl.template
│
├─ include/makrti/
│  ├─ client.hpp
│  ├─ object.hpp
│  ├─ configuration.hpp
│  └─ subscription.hpp
│
├─ src/
│  ├─ client/
│  ├─ configuration/
│  ├─ encoding/
│  ├─ transport/
│  │  └─ mock_transport.cpp
│  └─ c_api/
├─ dotnet/src/MAKRTI.Client/
├─ generated/
│
├─ tools/
│  ├─ generate-bindings.py
│  ├─ validate-fom.py
│  ├─ package.ps1 / package-linux.sh
│  └─ package-nuget.ps1
│
├─ apps/
│  └─ makrti-cli/
├─ tests/
│  ├─ unit/
│  ├─ contract/
│  └─ consumer/
├─ deploy/
│  └─ kubernetes/
├─ cmake/
│  ├─ GenerateFomBindings.cmake
│  └─ MakRtiClientConfig.cmake.in
└─ docs/
   ├─ build.md
   ├─ configuration.md
   ├─ fom-authoring.md
   └─ deployment.md
```

초기에는 단일 저장소로 관리한다. 언어별 구현과 배포 주기가 실제로 분리될 때만
상위 umbrella 저장소와 submodule 구조를 검토한다.

## 4. 메시지 계약

### 4.1 FDD

`definitions/fom/Simulation.xml`을 federation 메시지 계약의 단일 원본으로 사용한다.

FDD가 정의하는 항목은 다음과 같다.

- HLA object class와 attribute
- HLA interaction class와 parameter
- simple, enumerated, array, fixed record 등의 자료형
- transportation과 ordering
- publish/subscribe sharing 정보

IEEE 1516-2000을 기준으로 하므로 HLA Evolved의 FOM Module을 전제로 설계하지 않는다.
RTI에 전달하는 기본 산출물은 단일 FDD XML이다.

### 4.2 Client bindings

`definitions/bindings/client-bindings.xml`은 전체 FDD 중 이 라이브러리가 사용할
object와 interaction, publish/subscribe 방향을 정의한다.

FDD는 federation 전체 계약이고 bindings는 특정 client의 사용 정책이다.
환경별 연결 설정은 두 파일에 넣지 않는다.

### 4.3 생성 코드

FDD와 bindings에서 다음 코드를 생성한다.

- C++ message struct
- HLA attribute/parameter encode/decode
- object/interaction 이름과 typed binding metadata
- FDD 계약 hash

HLA handle 조회와 publish/subscribe 등록은 RTI API에 의존하므로 향후 MAK RTI adapter가
typed binding metadata를 사용해 수행한다.

1차 generator는 프로젝트에서 사용하는 자료형만 명시적으로 지원한다.
지원하지 않는 FOM 자료형은 묵시적으로 처리하지 않고 생성 단계에서 실패시킨다.

초기 지원 후보:

- 16/32/64-bit integer
- 32/64-bit floating point
- boolean
- ASCII/Unicode string
- enumerated type
- fixed record
- fixed/variable array
- opaque data

## 5. Runtime 구조

```text
Application
    -> MakRtiClient public API
        -> configuration and generated bindings
            -> IMakRtiTransport
                -> MockTransport
                -> future MakRti461Transport (별도 adapter)
                    -> MAK RTI 4.6.1 SISO DLC API
```

`MockTransport`는 SDK와 license가 없는 환경의 단위 테스트에 사용한다.
현재 구현에는 VR-Link header, library, 빌드 옵션 또는 runtime dependency를 넣지 않는다.
MAK RTI 4.6.1 설치본의 실제 header/library/example을 확인한 뒤 direct adapter를 같은
interface의 별도 target으로 추가한다. 이 원칙으로 검증되지 않은 vendor API를 추측해
코어에 고정하지 않는다.

현재 Public API는 다음 HLA 의미를 유지한다.

- transport connect/disconnect(실제 adapter에서는 federation join/resign에 대응)
- Object register/discover/update/remove
- Interaction send/receive
- Object와 Interaction의 별도 subscription
- Callback 수명과 thread 안전성

## 6. 설정

설정 우선순위는 다음과 같다.

```text
C++에서 직접 전달한 option
    > 환경변수
    > 선택한 makrti_client.*.xml
    > library 기본값
```

주요 환경변수:

```text
MAKRTI_HOME
MAKRTI_CONFIG_PATH
MAKRTI_FEDERATION_NAME
MAKRTI_FEDERATE_NAME
MAKRTI_FEDERATE_TYPE
MAKRTI_FDD_PATH
MAKRTI_BINDINGS_PATH
MAKRTI_RID_FILE
MAKRTI_LICENSE_FILE
MAKRTI_CALLBACK_MODE
MAKRTI_LOG_LEVEL
```

RID는 MAK RTI 고유 네트워크 및 runtime 설정으로 취급한다. 저장소에는 template만
포함하며 운영 RID와 license는 외부에서 주입한다.

## 7. 빌드 UX

```powershell
.\build.ps1 -Doctor
.\build.ps1 -Generate
.\build.ps1 -Target Windows -Configuration Release
.\build.ps1 -Test
.\build.ps1 -Package
```

현재 `-Doctor`는 다음을 검사한다.

- MAK RTI 4.6.1 설치 경로 및 제품 버전
- CMake, Python 및 MSVC x64 toolset
- `rtiexec` 실행 파일(MAKRTI_HOME이 있을 때)
- license 환경 설정 여부와 RID template
- FDD와 bindings 유효성
- generated contract hash의 최신 상태

MAK adapter 단계에서는 IEEE 1516 SISO DLC header/library, 제품 버전, ABI, RID와
license 연결, 최소 compile/link를 추가 검사한다. SDK가 없는 환경에서 경로나 library
이름을 추측해 통과시키지 않는다.

MAK RTI 4.6.1 Windows 배포본이 지원하는 Visual C++ toolset을 실제 설치본 기준으로
확정한다. Visual Studio 2022의 기본 toolset과 호환된다고 가정하지 않는다.

## 8. 구현 단계와 상태

### 단계 1: SDK 조사와 최소 연결 시험 — SDK 확보 후

- MAK RTI 4.6.1의 include, lib, bin, examples 구조 확인
- IEEE 1516 SISO DLC example과 library 조합 빌드
- `rtiexec` 실행
- federation create/join/resign 최소 프로그램 검증
- 정확한 library, namespace, compiler toolset 확정

### 단계 2: 빌드 골격 — 구현 완료

- CMake와 `build.ps1`
- `build.ps1 -Doctor`
- vendor dependency 없는 core/Mock build

### 단계 3: FDD 계약 검증 — 구현 완료

- 최소 `Simulation.xml`
- object 1개와 interaction 1개
- FDD XML 및 참조 유효성 검사
- bindings와 FDD 간 일치 검사

### 단계 4: 코드 생성 — 구현 완료

- C++ struct와 codec
- typed binding metadata와 codec
- FDD hash 및 stale generated code 검사

### 단계 5: MAK RTI direct transport — 설치 SDK 확보 후

- create/join/resign/destroy
- publish/subscribe
- register/discover/remove object
- update/reflect attributes
- send/receive interaction
- 1차로 evoked callback 방식 구현

VR-Link 도입이 확정되면 이 단계와 분리된 별도 adapter 제안으로 검토하며, 현재
저장소의 필수 또는 선택 dependency로 미리 추가하지 않는다.

### 단계 6: 설정과 CLI — core 범위 구현 완료

- XML profile loader와 환경변수 override
- `makrti-cli validate`
- `makrti-cli list`
- `makrti-cli demo`

제품 설치 진단은 `build.ps1 -Doctor`가 담당한다. 실제 transport가 추가되면
send/monitor 명령을 확장한다.

### 단계 7: 테스트 — Mock/contract 완료, RTI 통합은 SDK 확보 후

- codec round-trip
- Mock object/interaction 통신
- FDD/generated contract 일치 검사
- 잘못된 FDD와 설정 오류 테스트
- 설치된 CMake package 소비자 smoke test

실제 `rtiexec` 두 federate 통합 시험과 RID/license 오류 시험은 MAK adapter 단계에서
추가한다.

### 단계 8: 패키징과 컨테이너 검증 — 구현 완료

- Windows x64 static/shared/C ABI CMake 소비자 패키지
- Rocky Linux 9 x64 static/shared/C ABI 패키지
- `net8.0`/`net10.0` C# SDK와 Windows/Linux runtime NuGet 패키지
- Windows와 Rocky package-only 소비자 smoke test
- FDD, bindings, config 및 RID template 포함
- MAK runtime과 license의 재배포 가능 범위 확인
- Rocky Linux 9 재현 빌드용 multi-stage Docker image

## 9. 1차 범위에서 제외

- VR-Link dependency 및 adapter
- Time Management와 timestamp order
- Ownership Management
- Data Distribution Management
- MOM
- federation save/restore
- asynchronous callback
- RTIspy plug-in
- WAN Forwarder 자동 구성
- HLA Evolved 지원

## 10. MAK 제품과의 관계

다음 제품은 MAKRTI Client의 기본 dependency가 아니다.

- MAK Data Logger: 별도 federate로 HLA/DIS 데이터를 기록하고 재생하는 제품
- VR-Exchange: 서로 다른 FOM, RTI 또는 protocol을 연결하고 변환하는 제품
- MAK WebLVC Server: browser client를 HLA/DIS federation에 연결하는 gateway
- VR-Forces: 시나리오와 다수의 computer-generated forces를 실행하는 simulator
- VR-Vantage: HLA/DIS 객체를 2D/3D로 표현하는 image generator 및 시각화 제품

이 제품들은 MAKRTI Client를 대체하지 않는다. 개발 이후 interoperability 확인,
통합 시험, 기록/재생, web 연동 또는 시각화가 필요할 때 별도 연동 대상으로 검토한다.

## 11. 참고 자료

- MAK RTI 4.6.1 사양: https://www.mak.com/mak-one/support/help/specs/mak-rti
- MAK RTI 기능: https://www.mak.com/mak-one/tools/mak-rti/capabilities
- MAK FOM Editor: https://www.mak.com/mak-one/support/help/bonus-material
- vtmak-rtiexec 참고 구현: https://github.com/hlacontainers/vtmak-rtiexec
- DDSClient 빌드 구조 참고: https://github.com/saturnone1/DDSClient
