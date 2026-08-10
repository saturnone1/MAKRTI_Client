# MAK RTI 연계 제품 설명 및 도입 가이드

## 1. 문서 목적

이 문서는 MAK RTI 4.6.1과 IEEE 1516-2000(SISO DLC C++ API)을 사용하는
시스템을 기준으로 MAK의 주요 연계 제품을 설명한다.

검토 대상은 다음과 같다.

- MAK RTI 및 기본 실행·진단 도구
- VR-Link
- MAK Data Logger
- MAK WebLVC Server
- VR-Exchange
- VR-Forces
- VR-Vantage
- MAK FOM Editor

현재 확정된 개발 기준은 MAK RTI 4.6.1 직접 연동이다. VR-Link와 MAK Data Logger를
포함한 연계 제품의 도입 여부는 아직 확정하지 않았으며, 이 문서는 각 제품을 비교하고
견적·PoC 항목을 정리하기 위한 참고 자료다. 따라서 client 코어에는 이 제품들의 SDK나
runtime dependency를 선행 추가하지 않는다.

## 2. MAK 제품군 전체 관계

```text
                       ┌─ VR-Forces
                       │   시나리오와 가상 병력 시뮬레이션
                       │
                       ├─ VR-Vantage
                       │   2D/3D 상황 및 센서 영상 표시
                       │
HLA/DIS 애플리케이션 ──┼─ MAK Data Logger
                       │   데이터 기록·재생
                       │
                       ├─ MAK WebLVC Server
                       │   브라우저/WebSocket 연결
                       │
                       └─ VR-Exchange
                           FOM·RTI·프로토콜 변환
                                  │
                               MAK RTI
                           HLA 통신 기반 시설
```

간단히 비유하면 다음과 같다.

| 제품 | 역할 |
|---|---|
| MAK RTI | HLA 통신망 |
| VR-Link | 통신망을 쉽게 사용하는 개발 SDK |
| Data Logger | HLA/DIS 녹화기와 재생기 |
| WebLVC Server | 웹 브라우저용 게이트웨이 |
| VR-Exchange | 서로 다른 네트워크의 통역사 |
| VR-Forces | 가상 병력과 시나리오 실행 엔진 |
| VR-Vantage | 시뮬레이션 세계를 보여주는 화면 |

## 3. MAK RTI

MAK RTI는 HLA federate 사이의 통신을 제공하는 Run-Time Infrastructure다.

주요 역할:

- Federation Management
- Declaration Management
- Object Management
- Ownership Management
- Time Management
- Data Distribution Management
- Support Services
- Management Object Model

MAK RTI 4.6.1은 HLA 1.3, IEEE 1516-2000 SISO DLC API, IEEE 1516-2010
HLA Evolved를 지원한다.

### 3.1 rtiexec

Federation의 중앙 상태를 관리하는 실행 프로세스다.

- federation 생성과 제거
- federate 및 object identifier 관리
- synchronization point
- time-management 계산
- 중앙 지식이 필요한 HLA service 관리

모든 사용자 데이터가 rtiexec를 통과하는 것은 아니다. 설정에 따라 attribute와
interaction 데이터는 federate 사이에서 직접 전송될 수 있다.

### 3.2 LRC

Local RTI Component는 각 federate 프로세스에서 RTI API 호출과 실제 네트워크
통신을 연결한다.

- RTI Ambassador 호출 처리
- callback 생성
- 네트워크 송수신
- publish/subscribe 상태 관리
- rtiexec 및 다른 LRC와 연결

### 3.3 RTI Assistant

MAK RTI의 GUI 설정·진단 도구다.

- federation과 federate 조회
- object instance 조회
- publication/subscription 조회
- interaction 송수신 확인
- time-management 상태 확인
- RTI connection 구성
- federate 강제 resign 및 federation 종료
- 호출 지연과 네트워크 사용량 분석

### 3.4 RTIspy

RTI 내부의 API 호출과 네트워크 통신을 진단하거나 RTI 자체를 확장하는 도구와
plug-in API다.

일반 federate 개발에는 필요하지 않으며 커스텀 전송, 암호화, 압축 또는 RTI 내부
계측이 필요할 때 사용한다.

### 3.5 RTI Forwarder

서로 다른 LAN이나 WAN 사이에서 RTI 트래픽을 전달한다.

- multicast가 전달되지 않는 구간 연결
- TCP 기반 reliable 통신
- 다중 사이트 연결
- 방화벽 진입점 단순화
- 전송 필터링과 부하 분산

Kubernetes에서는 기본 overlay multicast 대신 Forwarder와 unicast/TCP 중심으로
구성하는 것이 안정적이다.

## 4. VR-Link

VR-Link는 MAK RTI에 포함된 단순 유틸리티가 아니라 별도로 판매되는 상위 레벨
시뮬레이션 네트워킹 SDK다.

```text
Application
    -> VR-Link API
        -> MAK RTI API 또는 다른 HLA RTI/DIS
```

### 4.1 주요 장점

- HLA byte buffer 대신 타입이 있는 C++ 객체 사용
- FOM data marshalling과 encode/decode
- object/attribute/interaction handle 관리
- object 등록·발견·삭제 관리
- publish/subscribe 처리
- 원격 객체 상태 repository
- callback 분배
- dead reckoning
- 변화한 attribute만 갱신
- 요청받은 attribute 재전송
- HLA 및 DIS에 대한 공통 상위 API
- FOM Code Generator
- FOM Mapper

MAK RTI API를 직접 사용하면 수백 줄이 필요한 federation join, handle 조회,
publish, encoding, callback, 예외 처리를 VR-Link에서는 소수의 상위 API 호출로
구현할 수 있다.

### 4.2 직접 MAK RTI 애플리케이션과 통신

VR-Link를 사용한 애플리케이션은 HLA 모드에서 일반 HLA federate로 동작한다.
상대편 애플리케이션이 VR-Link를 사용할 필요는 없다.

다음 조건이 일치하면 직접 MAK RTI API로 만든 federate와 통신할 수 있다.

- 같은 RTI connection과 federation
- 같은 FDD/FOM
- 같은 class, attribute, interaction 및 parameter 이름
- 같은 HLA data encoding과 byte order
- 호환되는 transportation/order 정책
- 대응되는 publication/subscription

VR-Link는 별도 독점 wire protocol을 상대방에 요구하지 않는다.

### 4.3 FOM Code Generator

사용자 FOM에서 다음과 같은 소스 골격을 생성한다.

- C++/C# 타입
- publisher
- reflected object
- object list
- interaction 송수신
- Visual Studio solution 및 UNIX build file

### 4.4 FOM Mapper

VR-Link 내부 객체 모델과 실제 federation FOM을 연결한다.

```text
VR-Link Entity 모델
        -> FOM Mapper
            -> RPR/NETN/사용자 FOM
```

FOM의 이름이나 구조가 바뀌어도 애플리케이션 상위 코드를 크게 바꾸지 않고
mapper를 변경해 대응할 수 있다. 의미가 완전히 다른 사용자 FOM은 VR-Link 확장
class와 추가 mapping이 필요할 수 있다.

### 4.5 컨테이너와 Kubernetes

VR-Link는 애플리케이션에 링크하는 library이므로 Linux 배포본을 사용할 경우
컨테이너화하기 좋은 편이다.

```text
Container
├─ Application
├─ VR-Link shared libraries
├─ MAK RTI LRC libraries
├─ FDD/FOM
├─ FOM Mapper
└─ RID/configuration
```

Kubernetes replica 하나는 HLA federate 하나가 된다. 일반 stateless web service처럼
무조건 replica를 늘리면 federate, object ownership 및 이름 충돌이 발생할 수 있다.

### 4.6 권장 버전

MAK RTI 4.6.1 기준 권장 검토 버전은 VR-Link 5.9.1이다.

- Windows 10/11
- RHEL 7/8/9 계열
- IEEE 1516-2000 SISO DLC
- RPR FOM 1.0/2.0
- NETN FOM 3.0
- 기타 FOM은 FOM Mapper 사용

VR-Link 5.9.1의 공식 maintenance 종료일은 2026-10-24이므로 장기 지원 조건을
구매 계약에 포함해야 한다.

## 5. MAK Data Logger

MAK Data Logger는 HLA 또는 DIS 네트워크의 데이터를 시간순으로 기록하고 재생하는
완성형 제품이다.

HLA 모드에서는 Logger 자체가 별도의 federate로 federation에 참가한다.

### 5.1 기록 대상

- object instance 등록과 발견
- attribute update
- interaction
- object removal
- 시간과 기록 metadata
- 사용한 FOM
- 선택적으로 동기화된 video stream

Data Logger는 단순 packet capture가 아니라 HLA object와 interaction을 이해하는
federate다.

### 5.2 재생

재생할 때 Logger가 object를 등록하고 attribute update와 interaction을 다시
전송한다. 다른 federate 입장에서는 원래 simulator가 다시 데이터를 전송하는
것처럼 보일 수 있다.

주요 용도:

- 회귀 시험
- 장애 재현
- After Action Review
- UI와 분석기 개발
- 시뮬레이터 없이 반복 재생
- HLA traffic 분석

### 5.3 편집과 분석

- 기록 구간 자르기와 합치기
- 시간 offset
- point/range annotation
- object/interaction filtering
- text와 ODBC database export
- HLA Traffic Analyzer
- 여러 Logger의 원격 제어

### 5.4 사용자 정의 FOM

RPR FOM과 NETN FOM은 기본 지원 범위가 넓다. 완전히 사용자 정의된 FOM은
FOM Mapper 또는 VR-Link extension이 필요할 수 있다.

FDD 파일만 제공하면 모든 사용자 class와 datatype을 자동으로 의미 해석한다고
가정하면 안 된다.

### 5.5 저장 위치

Logger 기록 파일은 사용자가 지정한 파일 경로에 저장할 수 있다. 컨테이너에서는
마운트한 PVC 또는 filesystem 경로를 출력 위치로 지정한다.

```text
Data Logger Container
└─ /recordings
   ├─ active
   └─ completed
```

권장 저장 흐름:

```text
Data Logger
    -> 고성능 PVC/local SSD
        -> 기록 완료
            -> NAS/S3/MinIO로 이전
```

S3는 일반 파일시스템이 아니므로 기록 중인 파일을 직접 S3 FUSE에 쓰기보다는
PVC에 기록한 뒤 완료 파일을 업로드하는 것이 안전하다.

Data Logger는 대규모·장시간 실행을 위해 여러 파일로 나누어 주기적으로 저장할
수 있다.

### 5.6 Kubernetes 배포

Data Logger는 stateful application으로 배포한다.

- StatefulSet
- 기본 replica 1
- PersistentVolumeClaim
- 충분한 termination grace period
- 종료 전 recording close/flush
- 저장 용량과 쓰기 지연 monitoring
- floating license server

여러 Logger가 같은 파일에 동시에 쓰지 않도록 해야 한다.

### 5.7 권장 버전

MAK RTI 4.6.1 기준 권장 검토 버전은 Data Logger 5.11.1이다.

- MAK RTI 4.6.1
- VR-Link 5.9.1 기반
- Windows 10/11
- RHEL 8/9 계열
- RPR FOM 1.0/2.0
- NETN FOM 3.0
- 기타 FOM은 FOM Mapper 사용

Data Logger 5.11.1의 공식 maintenance 종료일은 2026-12-19이므로 legacy support
또는 Premium Support 조건을 구매 계약에 포함해야 한다.

## 6. MAK WebLVC Server

WebLVC Server는 browser application을 HLA/DIS federation에 연결하는 gateway다.

```text
React/Browser
    -> WebSocket/WebLVC
        -> MAK WebLVC Server
            -> HLA/DIS
```

가능한 기능:

- entity/object 상태 구독
- 지도와 dashboard 표시
- interaction 전송
- browser에서 entity publish
- simulation 제어
- VR-Forces 및 VR-Vantage 원격 제어

React 버전과는 직접적인 관련이 없다. browser가 제공된 JavaScript library 또는
WebLVC protocol을 사용해 WebSocket으로 연결한다.

사용자 FOM은 FOM Mapper와 WebLVC 데이터 모델 mapping이 필요할 수 있다.

WebLVC Server 1.8은 공식적으로 Windows 10/11을 지원한다. Linux Kubernetes에
직접 배포하기보다는 Windows VM 또는 검증된 Windows container 환경에서 실행하고
React가 WSS로 접근하는 구성이 안전하다.

현재 웹 UI 연동 요구가 확정되지 않았으므로 구매 대상에서는 제외한다.

## 7. VR-Exchange

VR-Exchange는 서로 다른 FOM, RTI 또는 simulation protocol을 연결하는 runtime
bridge와 translator다.

지원 예:

- FOM A와 FOM B
- HLA 1.3과 IEEE 1516
- MAK RTI와 타사 RTI
- HLA와 DIS
- HLA와 TENA
- simulation과 C4I
- 일부 DDS 데이터 모델

```text
Protocol/FOM A
    -> Broker A
        -> VR-Exchange Portal
            -> Broker B
                -> Protocol/FOM B
```

DDS 공개 지원 범위는 Entity State, Fire, Detonation 중심이다. 임의의 RTI Connext
DDS 사용자 topic을 자동으로 HLA FOM으로 변환하는 범용 gateway로 보면 안 된다.

사용자 DDS topic은 다음 작업이 필요할 수 있다.

- DDS type와 topic adapter
- DDS field와 HLA attribute/parameter mapping
- Portal data model extension
- custom DDS broker
- QoS와 lifecycle 변환

따라서 현재 DDSClient의 사용자 정의 topic 전체를 변환하는 용도로는 구매
우선순위가 낮다.

## 8. VR-Forces

VR-Forces는 Computer Generated Forces(CGF)와 시나리오를 생성·실행하는 simulation
제품이다.

- 지상, 항공, 해상, 보병 및 우주 entity
- route와 waypoint
- 임무와 행동 계획
- 지휘 관계
- 센서와 무장
- 탐지와 교전
- 환경과 날씨
- 다수 entity의 AI 행동

VR-Forces가 계산한 상태와 event는 HLA 또는 DIS로 다른 시스템에 전달된다.
현재 시스템은 자체 simulation logic을 개발하므로 구매 대상에서 제외한다.

## 9. VR-Vantage

VR-Vantage는 실시간 2D/3D visualization과 image generation 제품이다.

- 2D 전술 상황도
- 3D battlefield visualization
- out-the-window 영상
- sensor channel
- 다중 display
- VR/MR HMD
- 날씨, 바다 및 particle effect
- tactical graphics

VR-Forces가 세계의 상태를 계산한다면 VR-Vantage는 그 상태를 시각화한다.
자체 웹/클라이언트 UI를 사용할 예정이므로 현재 구매 대상에서 제외한다.

## 10. MAK FOM Editor

FOM Editor는 HLA object model을 작성하고 시각화하는 보조 도구다.

- 기존 FOM import
- object/interaction/data type 편집
- IEEE 1516-2000 XML import/export
- HLA Evolved 및 HLA 1.3 형식 지원
- 문서용 object model 출력

무료로 제공되지만 정식 지원 수준에는 제한이 있다. FDD 작성과 검토 도구로
선택적으로 사용할 수 있다.

## 11. Docker/Kubernetes 공통 고려사항

### 11.1 네트워크

일반 Kubernetes CNI가 Pod 간 UDP multicast를 지원한다고 가정하지 않는다.

우선순위:

1. RTI Forwarder와 TCP/unicast 중심 구성
2. 필요하면 `hostNetwork`
3. multicast 전용 Multus/macvlan network

Pod IP는 재시작 시 바뀔 수 있으므로 Service DNS 또는 고정 Forwarder 주소를
사용한다.

### 11.2 FLEXlm

node-locked license는 Pod 이동과 재생성에 불리하다. floating license server가
적합하다.

```text
MAKLMGRD_LICENSE_FILE=27000@mak-license-server
```

- license 파일을 container image에 포함하지 않는다.
- Secret과 환경변수로 연결 정보를 주입한다.
- FLEXlm manager와 vendor daemon port를 방화벽에서 허용한다.
- Pod readiness에서 license checkout을 확인한다.

### 11.3 Runtime 재배포

다음 권한을 계약에서 명시적으로 확인한다.

- VR-Link/Logger runtime을 image에 포함할 수 있는지
- 사내 container registry 저장 가능 여부
- Pod replica와 동시 실행 instance 산정 방식
- 개발·시험·운영 cluster별 license 산정
- customer delivery image의 재배포 권한
- cold standby와 DR cluster 정책

## 12. 라이선스와 구매 정책

MAK 제품은 공개 정가가 아니라 사용 범위에 따른 견적 방식이다.

제공 가능한 큰 라이선스 형태에는 제품별 단품, Subscription, Private/Public Cloud,
Program, Site, Enterprise 등이 있다.

### 12.1 VR-Link 견적 항목

- developer seat 수
- Windows/Linux platform
- C++/C#/Java binding
- Code Generator
- FOM Mapper 개발
- runtime deployment
- container/Kubernetes
- customer redistribution

### 12.2 Data Logger 견적 항목

- concurrent Logger instance 수
- 개발·시험·운영 환경
- Windows/Linux
- Remote Control Logger
- Logger API와 plug-in
- custom FOM
- container/Kubernetes

Logger API나 plug-in을 직접 빌드하려면 VR-Link developer license가 필요하다.

### 12.3 Maintenance

일반 Maintenance:

- 새 release와 update
- OS/compiler/standard compatibility
- Support Portal
- MAK 개발자 기술지원
- license transfer

Premium Support:

- 지원 종료된 legacy version 지원
- 프로그램별 통합 지원
- 우선 대응
- customization과 consulting

목표 버전의 maintenance 종료가 임박했으므로 MAK RTI 4.6.1, VR-Link 5.9.1,
Data Logger 5.11.1에 대한 장기 지원 조건을 가격보다 먼저 확인해야 한다.

## 13. 현재 권장 검토안

```text
도입 미정 / 견적 및 PoC 후보
├─ VR-Link 5.9.1
│  ├─ C++ developer license
│  ├─ Windows x64
│  ├─ RHEL 8/9
│  ├─ Code Generator
│  ├─ FOM Mapper
│  └─ Docker/Kubernetes runtime 권한
│
└─ MAK Data Logger 5.11.1
   ├─ Linux runtime
   ├─ 운영 1 instance
   ├─ 시험/대기 1 instance
   ├─ Remote Control 여부 확인
   ├─ PVC/NAS 기록
   └─ custom FOM 및 Logger API 권한 확인
```

현재 client 코드에서 제외:

- WebLVC Server: 웹 UI에서 HLA 직접 참여가 필요할 때 재검토
- VR-Exchange: 서로 다른 protocol/FOM bridge가 필요할 때 재검토
- VR-Forces: CGF 및 scenario engine이 필요할 때 재검토
- VR-Vantage: 전용 2D/3D image generator가 필요할 때 재검토

VR-Link를 도입하지 않아도 MAK RTI 4.6.1 SISO DLC API를 직접 사용하는 client 개발은
가능하다. VR-Link를 선택하는 경우에도 별도 adapter와 빌드 target으로 격리하고, 실제
SDK로 compile/link/interop 시험을 통과한 후에만 통합한다.

## 14. 구매 문의 체크리스트

- [ ] MAK RTI 4.6.1 + IEEE 1516-2000 SISO DLC 지원 확인
- [ ] VR-Link 5.9.1 legacy 사용권
- [ ] Data Logger 5.11.1 legacy 사용권
- [ ] Windows와 Linux platform 포함 여부
- [ ] 개발자 seat와 floating/concurrent 조건
- [ ] Docker image runtime 포함 권한
- [ ] Kubernetes Pod/replica 산정 방식
- [ ] 사내 registry와 고객사 재배포 권한
- [ ] FOM Code Generator 포함 여부
- [ ] 사용자 FOM Mapper 개발 권한
- [ ] Logger API 및 plug-in 개발 권한
- [ ] Data Logger 동시 실행 instance 수
- [ ] Remote Control Logger 포함 여부
- [ ] 3년 이상 legacy/Premium Support
- [ ] 향후 MAK RTI 5.x upgrade 권한

## 15. 공식 참고 자료

- MAK RTI 기능: https://www.mak.com/mak-one/tools/mak-rti/capabilities
- MAK RTI 사양: https://www.mak.com/mak-one/support/help/specs/mak-rti
- VR-Link 기능: https://www.mak.com/mak-one/tools/vr-link/capabilities
- VR-Link 사양: https://www.mak.com/mak-one/support/help/specs/vr-link
- Data Logger 기능: https://www.mak.com/mak-one/tools/mak-data-logger/capabilities
- Data Logger 사양: https://www.mak.com/mak-one/support/help/specs/mak-data-logger
- WebLVC 기능: https://www.mak.com/mak-weblvc-server/capabilities
- WebLVC 사양: https://www.mak.com/mak-one/support/help/specs/mak-weblvc-server
- VR-Exchange 기능: https://www.mak.com/mak-one/tools/vr-exchange/capabilities
- VR-Forces: https://www.mak.com/mak-one/apps/vr-forces
- VR-Vantage: https://www.mak.com/mak-one/apps/vr-vantage/capabilities
- MAK FOM Editor: https://www.mak.com/mak-one/support/help/bonus-material
- MAK 라이선스 모델: https://www.mak.com/learn/flexible-licensing
- MAK Maintenance: https://www.mak.com/mak-one/support
