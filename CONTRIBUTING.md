# Contributing

변경은 작은 branch와 pull request로 제출합니다.

1. FDD 변경 시 bindings와 생성 코드를 함께 갱신합니다.
2. `./build.ps1 -Generate`와 `./build.ps1 -Configuration Debug -Test`를 통과시킵니다.
3. 상용 MAK header, library, license, RID 운영본 또는 로그의 민감 정보를 커밋하지 않습니다.
4. vendor adapter는 실제 대상 SDK로 compile/link/integration 검증한 경우에만 추가합니다.
5. 생성 파일을 직접 수정하지 않습니다.

버그 보고에는 재현 절차, 사용 profile 종류, compiler/CMake/Python 버전과 오류 메시지를
포함하되 license server 주소 등 비밀 값은 제거해 주세요.
