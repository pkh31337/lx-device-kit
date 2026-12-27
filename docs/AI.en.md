# Start live transcription in λx

[한국어](AI.md) · [Home](../README.en.md) · [I already have a key](#phone)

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

> **Cost**　You bring your own key (BYOK). OpenAI bills API usage to your account separately from ChatGPT. [Check your API balance](https://platform.openai.com/account/billing)

## 3. Say one sentence

Tap **Live → Transcribe → Record on phone**. The first time, tap **Continue** and allow microphone access.

Say “Let's meet Friday at three.” When your words appear, it worked. Tap the red stop button. Open the new item in **Recordings**, select **Transcript**, then tap a sentence to hear it again.

<a id="help"></a>

## If you get stuck

- **Can't find Set up AI?** Exit the demo and open **Settings → AI services**. If OpenAI appears under **Your services**, tap it.
- **Closed the window before copying?** Delete the key you just made on the [API keys page](https://platform.openai.com/api-keys) and create another.
- **Saved the key but see no text?** Check your [API balance](https://platform.openai.com/account/billing). If it's empty, tap **Add payment details** and review the amount and auto-recharge setting. If you have credit, try **Settings → AI services → Transcription → Try with a sample**.

<a id="local"></a>

**Prefer to skip the key?** On supported phones, choose **Set up AI → Run on this phone** and download the model. Recording and playback alone need neither a key nor a model.
