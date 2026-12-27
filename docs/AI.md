# λx로 실시간 받아쓰기 시작하기

[English](AI.en.md) · [첫 화면](../README.md) · [잔액이 있어요](#openai) · [키도 있어요](#phone)

[보드나 컴퓨터의 녹음을 이미 가져왔어요](#imported)

<a id="billing"></a>

## 처음이라면 OpenAI 잔액부터 확인하세요

**[OpenAI 결제 화면 열기](https://platform.openai.com/account/billing)**

로그인한 뒤 **Credit balance** 또는 **Credit remaining**을 보세요. 크레딧은 받아쓰기에 쓸 돈을 미리 충전해 둔 잔액입니다. ChatGPT 구독료와 API 이용료는 별도입니다.

- **잔액이 있으면** 바로 [키 만들기](#openai)로 가세요.
- **처음이고 0달러라면** 아래를 펼치세요. 카드를 등록하고 **5달러를 한 번 충전**하는 예시입니다. 세금은 별도입니다. [결제 없이 폰에서 해 보기](#local)

<details>
<summary><strong>첫 충전 따라 하기 · 실제 화면 5장 (온라인)</strong></summary>

### ① 결제 수단 등록 시작

**Add payment details**를 누르세요. 이미 카드가 있다면 **Buy credits** 또는 **Add to credit balance**를 눌러 금액을 고르세요.

![잔액 0달러 아래 Add payment details 버튼](https://phandonggiang.com/bai-viet/api/277651dd9898131a.webp)

### ② 카드 정보 입력

주소가 **platform.openai.com**인지 확인하세요. 카드 정보는 결제 화면에만 입력하세요.

- **Card information**에 카드 번호, 유효기간(월/년), 보안 코드(CVC)를 입력하세요.
- **Name on card**에는 카드에 적힌 이름을, **Billing address**에는 카드 청구지 주소와 우편번호를 입력하세요.

**Continue**를 누르세요.

![카드 번호와 이름, 청구지 주소를 적는 빈 양식과 오른쪽 아래 Continue](https://phandonggiang.com/bai-viet/api/6ae2ee008a43756d.webp)

### ③ 5달러 입력하고 자동 충전 끄기

**Initial credit purchase**에 처음 보이는 **10**을 지우고 **5**를 입력하세요. 최소 충전액은 5달러입니다.

**Use auto-reload**는 잔액이 줄면 카드로 자동 결제하는 기능입니다. 처음에는 켜져 있으니 한 번만 충전하려면 **꺼 주세요.** 아래 화면에서는 **Yes, automatically recharge** 옆 체크를 해제하면 됩니다.

금액이 5달러이고 자동 충전이 꺼져 있는지 확인한 뒤 **Continue**를 누르세요.

![5달러를 입력하고 자동 충전 체크를 해제해 아래 입력란이 흐려진 화면](https://ke1gtech.com/wp-content/uploads/2025/08/P20.webp)

### ④ 실제 결제 금액 확인

**Payment summary**에서 카드와 최종 결제 금액을 확인하세요. 아래 예시는 충전액 5달러에 세금 0.50달러가 붙어 합계가 **5.50달러**입니다. 세금은 지역에 따라 달라집니다.

본인 화면에 표시된 금액으로 결제하려면 **Confirm payment**를 누르세요.

![결제 직전 충전액, 세금, 합계와 Confirm payment 버튼](https://ke1gtech.com/wp-content/uploads/2025/08/P21.webp)

### ⑤ 충전됐는지 확인

**Credit balance**에 잔액이 보이고 **Auto recharge is off**라고 나오면 끝입니다. 바로 바뀌지 않으면 다시 결제하지 말고 몇 분 뒤 [잔액을 확인하세요](https://platform.openai.com/account/billing).

![충전 후 잔액 5달러와 자동 충전 꺼짐 표시](https://cdn.analyticsvidhya.com/wp-content/uploads/2024/10/Credit-Balance.webp)

[이제 키 만들기](#openai) · [이미 키가 있다면 λx에 붙여넣기](#phone)

화면은 계정과 언어에 따라 다를 수 있습니다. [OpenAI의 선불 결제 안내](https://help.openai.com/en/articles/8264644-setting-up-and-managing-prepaid-api-billing)

화면 출처　[①② Phan Đông Giang](https://phandonggiang.com/bai-viet/cach-lay-api-key-cua-openai) · [③④ SAP × AI Insights](https://ke1gtech.com/openai-api-free-low-cost/) · [⑤ Analytics Vidhya](https://www.analyticsvidhya.com/blog/2024/10/openai-api-key-and-add-credits/)

</details>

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

> 내 계정에서 만든 키로 연결합니다(BYOK). OpenAI를 이용한 만큼 잔액이 줄어듭니다.

## 3. 한 문장 말해 보기

이미 가져온 파일이 있으면 [그 녹음으로 받아쓰기](#imported)로 이동하세요.

**실시간 → 받아쓰기 → 폰으로 녹음**을 누르세요. 처음에는 **계속**을 누르고 마이크 사용을 허용하세요.

“금요일 세 시에 만나요”라고 말해 보세요. 화면에 말한 내용이 나타나면 성공입니다. 빨간 정지 버튼을 누른 뒤 **기록 → 방금 녹음한 항목 → 텍스트**에서 문장을 누르면 그 부분을 다시 들을 수 있습니다.

**보드나 컴퓨터에서 바로 받아쓰려면** [연속 녹음기로 연결하고 두 언어로 대화하기](LIVE.md#ai)를 따라 하세요.

<a id="imported"></a>

## 녹음기나 컴퓨터에서 가져온 파일이 있나요?

1. **키를 처음 만든다면** [잔액과 첫 충전](#billing) → [API 키 발급](#openai) → [λx에 키 넣기](#phone)를 마치세요. 이미 키가 있으면 바로 다음 단계로 가세요.
2. **기록**에서 직접 말한 3초 녹음을 열고 재생하세요. `PC audio` 또는 `Button test`에서 내 목소리가 들려야 합니다. `Sample 01`은 말이 없는 시험음입니다.
3. 오른쪽 위 **⋯ → 녹음 분석**을 누르세요. 화면에 **분석하기**가 보이면 바로 눌러도 됩니다. **받아쓰기 → 분석하기**를 선택하세요. OpenAI를 선택했다면 이번 녹음이 전송되고 API 요금이 듭니다.
4. **텍스트**에서 방금 말한 문장을 눌러 들어 보세요. 이미 분석한 기록에는 **녹음 다시 분석**이 보입니다. 기존 결과를 바꿀 수 있으니 새 시험 녹음으로 해 보세요.

![녹음기에서 가져온 소리를 재생한 뒤 받아쓰기 하는 순서](art/voice-path-ko.svg)

<a id="help"></a>

## 막혔을 때

- **AI 준비가 안 보여요.** 둘러보기를 종료하고 **설정 → AI 서비스**를 여세요. **연결한 서비스**에 OpenAI가 있으면 누르세요.
- **복사하기 전에 창을 닫았어요.** [키 발급 화면](https://platform.openai.com/api-keys)에서 방금 만든 키를 삭제하고 다시 만드세요.
- **저장했는데 글이 안 나와요.** 잔액이 없다면 [충전 방법](#billing)을 확인하세요. 잔액이 있다면 **설정 → AI 서비스 → 받아쓰기 → 예시로 시험하기**를 눌러 보세요.

<a id="local"></a>

**키 없이 해 보려면** 지원되는 폰에서 **AI 준비 → 폰 안에서 처리**를 선택하고 모델을 받으세요. 녹음과 재생만 할 때는 키도 모델도 필요 없습니다.
