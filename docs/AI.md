# λx에서 AI로 첫 녹음을 받아쓰기

[English](AI.en.md) · [첫 화면](../README.md) · [OpenAI 키 만들기](#openai) · [앱에 키 넣기](#phone) · [문제 해결](#help)

**λx는 대화를 녹음하면서 AI로 실시간 받아쓰기와 통역을 하고, 녹음이 끝나면 내용을 요약해 주는 앱입니다.** 예를 들어 “목요일까지 견적서를 보내겠습니다”라고 말해 보세요. 받아쓰기에서 그 문장을 누르면 실제 목소리를 다시 듣고 날짜가 맞는지 확인할 수 있습니다. 긴 상담은 결정 사항을 요약하고 상담 확인서로 정리해 보세요.

보드 없이 **폰으로 녹음하기**를 선택하세요. 아래 안내에 따라 키를 입력하면 내 목소리로 실시간 받아쓰기를 시험할 수 있습니다. 설정이 어렵다면 **기기 없이 둘러보기**에서 예시를 볼 수 있습니다. λx 1.23.0 기준입니다.

## API 키가 꼭 필요한가요?

| 하고 싶은 일 | 준비할 것 |
| --- | --- |
| 녹음하고 듣기, [ESP32 실습](ESP32.md)에서 소리 가져오기 | 키가 필요 없습니다. AI 설정은 나중에 해도 됩니다. |
| 폰에서 직접 받아쓰기 | **설정 → AI 서비스 → AI 준비**를 열고 **폰 안에서 처리**에서 지원 표시를 확인한 뒤 모델을 받습니다. 해당 기능에 외부 키가 필요 없습니다. 지원하는 기능은 폰에 따라 다릅니다. |
| OpenAI로 받아쓰기·번역·요약하기 | 인터넷 연결과 **내 계정에서 만든 OpenAI API 키**가 필요합니다. 키를 앱에 직접 넣어야 하며 사용량에 따라 비용이 듭니다. |

**BYOK(Bring Your Own Key)는 내가 발급받은 키로 AI 서비스를 연결하는 방식입니다.** API 키는 λx에서 보낸 요청이 누구의 계정에 속하는지 알려 주는 비밀 코드입니다. 예를 들어 받아쓰기는 폰에서 처리하고, 요약과 문서 작성은 OpenAI에 맡길 수 있습니다. 외부 서비스를 선택한 기능에 필요한 음성이나 글은 그 서비스로 전송됩니다. 대화 상대에게 녹음과 외부 처리에 대해 알리고 동의를 받으세요.

**ChatGPT를 유료로 쓰고 있어도 API 이용료는 따로 계산됩니다.** ChatGPT 로그인만으로 λx가 연결되지는 않습니다. 먼저 [API 잔액](https://platform.openai.com/account/billing)을 확인하세요. [OpenAI의 결제 안내](https://help.openai.com/en/articles/9039756-managing-billing-for-chatgpt-and-the-api-platform)

![녹음과 재생, 폰 안에서 AI 사용, OpenAI 연결에 각각 필요한 것](art/ai-ko.svg)

<a id="openai"></a>

## 1. OpenAI 사이트에서 내 키 만들기

키 발급과 입력은 직접 하세요. 화면을 공유하고 있다면 먼저 공유를 끄세요. Claude Code나 Codex로 보드를 준비하는 동안에도 키는 필요 없습니다. 폰 브라우저에서 시작하면 다른 기기로 키를 옮기지 않아도 됩니다.

1. [OpenAI Platform의 API keys](https://platform.openai.com/api-keys)를 엽니다. 주소가 **platform.openai.com**인지 확인하고 로그인합니다. 처음이라면 화면에 따라 가입과 계정 설정을 마치세요.
2. **조직과 프로젝트**를 확인합니다. 조직은 비용을 내는 계정이고, 프로젝트는 키와 사용량을 구분하는 작업 공간입니다. 개인 실습이라면 본인 조직에서 사용 가능한 **Default project**를 선택할 수 있습니다. 회사 조직만 보이면 먼저 관리자에게 확인하세요.
3. 같은 조직의 [Billing](https://platform.openai.com/account/billing)에서 쓸 수 있는 크레딧을 확인합니다. 잔액이 없고 유료로 계속하려면 **Add payment details**에서 결제 수단을 등록합니다. 이미 등록했다면 **Buy credits** 또는 **Add to credit balance**에서 금액을 확인합니다. 한 번만 충전하려면 **Use auto-reload**를 끄고 결제 내용을 확인하세요. [선불 충전과 자동 결제 안내](https://help.openai.com/en/articles/8264644-setting-up-and-managing-prepaid-api-billing)
4. [API keys](https://platform.openai.com/api-keys)로 돌아와 **+ Create new secret key**를 누릅니다. 소유자를 묻는다면 본인(**You**)을 고르세요. 이름에는 나중에 알아보기 쉽게 `lx-phone`을 적고 프로젝트를 다시 확인합니다.
5. **Permissions**는 이 키로 허용할 작업입니다. 가능하면 **Restricted**에서 쓸 기능에 필요한 권한만 주세요. 연결 확인에는 모델 목록 읽기(`GET /models`), 받아쓰기에는 음성 변환 요청(`POST /audio/transcriptions`), 번역과 요약에는 답변 생성(`POST /responses`)이 필요합니다. **Read only**로는 받아쓰기나 요약을 요청할 수 없습니다. 만료일과 월 지출 한도 항목이 보이면 시험 범위에 맞게 설정하세요. [권한 설정 화면 예시](https://help.openai.com/en/articles/9186755-managing-projects-in-the-api-platform)
6. **Create secret key**를 누르고 **Copy**로 키 전체를 복사합니다. **전체 키는 만들 때 한 번만 표시됩니다.** 잃어버렸다면 그 키를 삭제하고 새로 만드세요. [키 발급 및 삭제 안내](https://help.openai.com/en/articles/4936850-where-do-i-find-my-openai-api-key)

<a id="phone"></a>

## 2. λx에 키 넣기

<table>
<thead><tr>
  <th width="33.33%" align="center">AI 서비스</th>
  <th width="33.33%" align="center">AI 준비</th>
  <th width="33.33%" align="center">키 입력</th>
</tr></thead>
<tbody><tr>
  <td><img src="screens/ai-overview-ko.png" alt="처음 연 AI 서비스 화면" width="100%"></td>
  <td><img src="screens/ai-setup-ko.png" alt="OpenAI 키 넣기와 폰 안에서 처리 중 선택" width="100%"></td>
  <td><img src="screens/ai-key-ko.png" alt="OpenAI의 빈 API 키 입력란과 저장, 연결 확인" width="100%"></td>
</tr></tbody>
</table>

1. 둘러보기 중이면 종료한 뒤 **설정 → AI 서비스 → AI 준비 → OpenAI 키 넣기**를 누르세요. **AI 준비**가 보이지 않으면 **연결한 서비스 → OpenAI**를 선택하세요. **키 받는 곳 열기**는 위의 발급 페이지로 이동합니다.
2. **API 키** 칸 오른쪽의 붙여넣기 아이콘을 누릅니다. **연결 확인**을 눌러 모델 목록을 불러올 수 있는지 확인하고 **저장**을 누릅니다. 전송할 정보와 목적지를 읽고 동의하는 경우에만 **동의**를 누르세요. 붙여넣은 뒤에는 클립보드에 다른 문구를 복사해 두세요.
3. **설정 → AI 서비스**에서 **받아쓰기**, **번역·제목**, **조언·요약·문서**를 각각 열고 처리할 곳을 확인하세요. 예를 들어 요약과 문서 작성을 외부에 맡기려면 **조언·요약·문서**에서 OpenAI를 고르고, 나머지는 폰에서 지원하는지 확인하세요.
4. **받아쓰기 → 예시로 시험하기**로 짧은 예시를 먼저 확인합니다. 선택한 서비스로 요청이 전송되며 비용이 들 수 있습니다. 글이 나오면 자신의 목소리로 짧게 녹음하고 **기록 → 텍스트**에서 결과를 확인하세요. [OpenAI 사용량](https://platform.openai.com/analytics/usage)에서 해당 프로젝트의 비용도 확인할 수 있습니다.

**키를 안전하게 관리하세요.** 본인만 쓰는 기기에서 앱 전용 키를 사용하세요. 발급 화면을 캡처하거나 채팅, 에이전트, 지원 문의, 소스 코드, 보드에 키를 넣지 마세요. OpenAI는 모바일 앱에 키를 배포하는 위험을 경고하며 개발자에게 서버에서 관리할 것을 권합니다. 폰에 키를 두고 싶지 않다면 **폰 안에서 처리**를 선택하세요. [OpenAI 키 관리 권고](https://help.openai.com/en/articles/5112595-best-practices-for-api-key-safety)

<a id="help"></a>

## 3. 잘 안 될 때

| 상황 | 확인할 곳 |
| --- | --- |
| 키 만들기 버튼이 없어요 | 프로젝트가 맞는지, 키를 만들 권한이 있는지 확인합니다. 조직에서는 관리자에게 권한을 요청하세요. 다른 사람의 키를 빌리지 마세요. |
| 키가 거부됐어요 | 입력한 것이 키의 이름이나 일부만 보이는 문자열인지 확인합니다. 만료되거나 삭제된 키는 새로 발급받아 바꿉니다. |
| 연결 확인은 되는데 요약이 안 돼요 | 연결 확인은 모델 목록을 조회합니다. **조언·요약·문서**에서 서비스·모델을 확인하고, 프로젝트의 모델 접근 권한, 키의 요청 권한과 크레딧을 살펴보세요. |
| 키가 노출됐거나 사용을 멈추고 싶어요 | [API keys](https://platform.openai.com/api-keys)에서 해당 키 옆 휴지통으로 폐기합니다. λx의 **AI 서비스 → OpenAI → 저장된 키 지우기**로 폰에서도 지우세요. 폰에서만 지우면 발급한 키는 여전히 유효합니다. 노출됐다면 사용 내역도 확인하세요. |

[ESP32로 내 목소리 녹음하기](ESP32.md#record) · [앱으로 할 수 있는 일](../README.md)
