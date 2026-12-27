# Start live transcription in λx

[한국어](AI.md) · [Home](../README.en.md) · [I have credit](#openai) · [I have a key too](#phone)

[I already imported a recording](#imported)

<a id="billing"></a>

## First time? Check your OpenAI balance

**[Open OpenAI billing](https://platform.openai.com/account/billing)**

Sign in and look for **Credit balance** or **Credit remaining**. Credits pay for API use, including transcription. ChatGPT subscriptions and API usage are billed separately.

- **Have credit?** Go straight to [creating a key](#openai).
- **New account with a zero balance?** Expand the steps below to add a card and **buy $5 in credits once**, plus any tax. You can also [try on-device transcription without paying](#local).

<details>
<summary><strong>First payment · 5 screenshots (online)</strong></summary>

### ① Add a payment method

Tap **Add payment details**. If a card is already on file, tap **Buy credits** or **Add to credit balance** to choose an amount.

![Add payment details below a zero balance](https://phandonggiang.com/bai-viet/api/277651dd9898131a.webp)

### ② Enter your card details

Check that you are on **platform.openai.com**. Enter payment details only on that billing page.

- Under **Card information**, enter the card number, expiry date (month/year) and security code (CVC).
- Under **Name on card**, enter the name as printed on your card. Under **Billing address**, enter the billing address and postal code for the card.

Tap **Continue**.

![Blank card, name and billing address fields with Continue at the bottom right](https://phandonggiang.com/bai-viet/api/6ae2ee008a43756d.webp)

### ③ Buy $5 in credits once

Under **Initial credit purchase**, replace the default **10** with **5**. The minimum purchase is $5.

**Use auto-reload** charges your card again when the balance runs low. It starts on. **Turn it off** for a one-time purchase. In the screenshot below, that means clearing the **Yes, automatically recharge** checkbox.

Check that the amount is $5 and auto-reload is off, then tap **Continue**.

![Amount set to 5 with automatic recharge unchecked and the lower fields disabled](https://ke1gtech.com/wp-content/uploads/2025/08/P20.webp)

### ④ Check the amount due

Under **Payment summary**, check the card and the total including tax. The example shows $5 of credit plus $0.50 tax, for a total of **$5.50**. Tax varies by location.

Tap **Confirm payment** only if you want to pay the amount shown on your screen.

![Review the credit purchase, tax and total above Confirm payment](https://ke1gtech.com/wp-content/uploads/2025/08/P21.webp)

### ⑤ Check your balance

Look for your updated **Credit balance** and **Auto recharge is off**. If the balance hasn't changed yet, wait a few minutes and [check it again](https://platform.openai.com/account/billing) before making another purchase.

![Five dollars of credit with automatic recharge off](https://cdn.analyticsvidhya.com/wp-content/uploads/2024/10/Credit-Balance.webp)

[Create a key](#openai) · [Already have a key? Paste it into λx](#phone)

Labels may vary by account and language. [OpenAI's prepaid billing guide](https://help.openai.com/en/articles/8264644-setting-up-and-managing-prepaid-api-billing)

Screenshots from [①② Phan Đông Giang](https://phandonggiang.com/bai-viet/cach-lay-api-key-cua-openai), [③④ SAP × AI Insights](https://ke1gtech.com/openai-api-free-low-cost/) and [⑤ Analytics Vidhya](https://www.analyticsvidhya.com/blog/2024/10/openai-api-key-and-add-credits/).

</details>

<a id="openai"></a>

## 1. Copy your OpenAI key

**[Open the API keys page on this phone](https://platform.openai.com/api-keys)**

Sign in. If you land on a different page after signing up, open the link again. In λx, **Set up AI → Get a key** takes you to the same page.

1. Tap **+ Create new secret key**.
2. If asked for a name, enter `lx-phone`. Tap **Create secret key**.
3. Tap **Copy** and return to λx. **This is the only time you can see the full key.**

![OpenAI buttons in order. Start a new key, create it, then copy it](art/ai-en.svg)

Treat the key like a password. Never take a screenshot of it or send it to anyone.

<a id="phone"></a>

## 2. Paste it into λx

The first time you open λx, tap **Record on phone** at the bottom.

1. On the **Live** tab, tap **Set up AI → Enter OpenAI key**.
2. Tap the clipboard icon on the right of the **API key** field to paste. Tap **Save** at the bottom.
3. If prompted, tap **Agree** only if you agree to send audio and text to OpenAI.

<table>
<thead><tr>
  <th width="33.33%" align="center">Set up AI</th>
  <th width="33.33%" align="center">Enter key</th>
  <th width="33.33%" align="center">Save</th>
</tr></thead>
<tbody><tr>
  <td><img src="screens/phone-ready-en.png" alt="Set up AI is the second option on the Live tab" width="100%"></td>
  <td><img src="screens/ai-setup-en.png" alt="The white Enter OpenAI key button in the first panel" width="100%"></td>
  <td><img src="screens/ai-key-en.png" alt="Paste icon in the empty API key field and Save at the bottom" width="100%"></td>
</tr></tbody>
</table>

> You bring your own key (BYOK). OpenAI deducts the cost of your requests from your API balance.

## 3. Say one sentence

If you already have a clip, [transcribe that file](#imported).

Tap **Live → Transcribe → Record on phone**. The first time, tap **Continue** and allow microphone access.

Say “Let's meet Friday at three.” When your words appear, it worked. Tap the red stop button. Open the new item in **Recordings**, select **Transcript**, then tap a sentence to hear it again.

**For a board or computer**, [connect a live recorder and try interpreting](LIVE.en.md#ai).

<a id="imported"></a>

## Already imported a recording from your device or computer?

1. **First key?** [Check your balance](#billing), [create your API key](#openai) and [save it in λx](#phone). If it is ready, continue below.
2. Play the three-second clip in **Recordings**. Listen for your voice in `PC audio` or `Button test`. `Sample 01` is a tone with no speech.
3. Open **⋯ → Analyze recording** or tap **Analyze** if visible. Choose **Transcribe → Analyze**. Selecting OpenAI sends this clip for processing and uses API credit.
4. In **Transcript**, tap the sentence to hear your words again. Analyzing an existing transcript again can replace earlier results. Practice with a fresh clip.

![From imported audio to the transcript](art/voice-path-en.svg)

<a id="help"></a>

## If you get stuck

- **Can't find Set up AI?** Exit the demo and open **Settings → AI services**. If OpenAI appears under **Your services**, tap it.
- **Closed the window before copying?** Delete the key you just made on the [API keys page](https://platform.openai.com/api-keys) and create another.
- **Saved the key but see no text?** If your balance is empty, [check the steps to add credit](#billing). If you have credit, try **Settings → AI services → Transcription → Try with a sample**.

<a id="local"></a>

**Prefer to skip the key?** On supported phones, choose **Set up AI → Run on this phone** and download the model. Recording and playback alone need neither a key nor a model.
