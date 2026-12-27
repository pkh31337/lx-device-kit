# λx로 실시간 받아쓰기 시작하기

[English](AI.en.md) · [첫 화면](../README.md) · [이미 키가 있어요](#phone)

<a id="openai"></a>

## 1. OpenAI에서 키 복사하기

**[이 폰에서 OpenAI 키 발급 화면 열기](https://platform.openai.com/api-keys)**

로그인하세요. 가입 후 다른 화면이 나오면 위 링크를 다시 누르세요. λx의 **AI 준비 → 키 받는 곳 열기**로도 갈 수 있습니다.

1. **+ Create new secret key**를 누르세요.
2. 이름을 물으면 `lx-phone`이라고 적고 **Create secret key**를 누르세요.
3. **Copy**를 누르고 λx로 돌아오세요. **키 전체는 이때만 보입니다.**

![OpenAI에서 누를 버튼 순서. 새 키 만들기, 발급하기, 복사하기](art/ai-ko.svg)

키는 비밀번호와 같습니다. 캡처하거나 다른 사람에게 보내지 마세요.

<a id="phone"></a>

## 2. λx에 붙여넣기

처음 열었다면 맨 아래 **폰으로 녹음하기**를 누르세요.

1. **실시간** 탭에서 **AI 준비 → OpenAI 키 넣기**를 누르세요.
2. **API 키** 칸 오른쪽의 클립보드 모양을 눌러 붙여넣고, 아래 **저장**을 누르세요.
3. 전송 안내가 뜨면 음성과 글을 OpenAI로 보내도 되는지 확인하고 **동의**를 누르세요.

<table>
<thead><tr>
  <th width="33.33%" align="center">AI 준비</th>
  <th width="33.33%" align="center">키 넣기</th>
  <th width="33.33%" align="center">저장</th>
</tr></thead>
<tbody><tr>
  <td><img src="screens/phone-ready-ko.png" alt="실시간 탭의 시작하기 전에 목록에서 두 번째 AI 준비" width="100%"></td>
  <td><img src="screens/ai-setup-ko.png" alt="AI 서비스 연결 아래 흰색 OpenAI 키 넣기 버튼" width="100%"></td>
  <td><img src="screens/ai-key-ko.png" alt="빈 API 키 칸 오른쪽의 붙여넣기 아이콘과 화면 아래 저장 버튼" width="100%"></td>
</tr></tbody>
</table>

> **내 계정으로 만든 키를 쓰는 방식(BYOK)입니다.** API 이용료는 ChatGPT 구독료와 별도입니다. [API 잔액 확인](https://platform.openai.com/account/billing)

## 3. 한 문장 말해 보기

**실시간 → 받아쓰기 → 폰으로 녹음**을 누르세요. 처음에는 **계속**을 누르고 마이크 사용을 허용하세요.

“금요일 세 시에 만나요”라고 말해 보세요. 화면에 말한 내용이 나타나면 성공입니다. 빨간 정지 버튼을 누른 뒤 **기록 → 방금 녹음한 항목 → 텍스트**에서 문장을 누르면 그 부분을 다시 들을 수 있습니다.

<a id="help"></a>

## 막혔을 때

- **AI 준비가 안 보여요.** 둘러보기를 종료하고 **설정 → AI 서비스**를 여세요. **연결한 서비스**에 OpenAI가 있으면 누르세요.
- **복사하기 전에 창을 닫았어요.** [키 발급 화면](https://platform.openai.com/api-keys)에서 방금 만든 키를 삭제하고 다시 만드세요.
- **저장했는데 글이 안 나와요.** [API 잔액](https://platform.openai.com/account/billing)이 없다면 **Add payment details**에서 결제 금액과 자동 충전 여부를 확인하세요. 잔액이 있다면 **설정 → AI 서비스 → 받아쓰기 → 예시로 시험하기**를 눌러 보세요.

<a id="local"></a>

**키 없이 해 보려면** 지원되는 폰에서 **AI 준비 → 폰 안에서 처리**를 선택하고 모델을 받으세요. 녹음과 재생만 할 때는 키도 모델도 필요 없습니다.
