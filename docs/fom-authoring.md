# FDD와 코드 생성

`definitions/fom/Simulation.xml`이 federation 계약의 원본이고,
`definitions/bindings/client-bindings.xml`은 이 client가 사용할 class와 방향을 고릅니다.

## 변경 절차

1. FDD에 datatype, object attribute 또는 interaction parameter를 정의합니다.
2. client가 사용할 leaf class를 bindings에 추가합니다.
3. `./build.ps1 -Generate`를 실행합니다.
4. 생성된 `messages.hpp`, `bindings.hpp`, `bindings.cpp`와 contract hash를 함께 검토합니다.
5. `./build.ps1 -Test`로 codec과 stale contract 검사를 수행합니다.

생성기는 참조되지 않은 datatype, 중복 field, 없는 class, 잘못된 direction과 지원하지 않는
datatype을 오류로 처리합니다. 인식하지 못한 표현을 임의의 byte 배열로 낮추지 않습니다.

현재 예제 계약은 Aircraft object와 WeaponFire interaction을 보여주기 위한 출발점이며,
DDSSim.xml 형식을 전제로 하지 않습니다. 실제 federation FDD로 교체할 때 상대 federate와
class/field 이름, datatype, endian, transportation, ordering을 동일하게 맞춰야 합니다.

`generated/`는 재현 가능한 산출물이므로 직접 수정하지 않습니다. 입력 XML 두 파일의
SHA-256 contract hash로 오래된 생성 코드가 CI에서 거부됩니다.

codec의 octet-boundary 동작은 IEEE HLA encoding API를 구현하는 OpenRTI의
[basic data elements](https://github.com/onox/OpenRTI/blob/master/src/rti1516e/BasicDataElements.cpp),
[fixed record](https://github.com/onox/OpenRTI/blob/master/src/rti1516e/HLAfixedRecord.cpp),
[variable array](https://github.com/onox/OpenRTI/blob/master/src/rti1516e/HLAvariableArray.cpp)
구현과도 교차 확인했습니다. 최종 MAK RTI 상호운용 판정은 MAK RTI 4.6.1 SDK의
encoding helper 결과와 실제 federate 통합 시험으로 수행해야 합니다.
