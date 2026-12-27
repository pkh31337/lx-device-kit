# Transcribe your first recording with AI in λx

[한국어](AI.md) · [Home](../README.en.md) · [Create an OpenAI key](#openai) · [Set up λx](#phone) · [Troubleshooting](#help)

**λx records conversations on iPhone and Android. AI transcribes or interprets speech in real time and can summarize the recording afterward.** Try saying “I'll send the quote by Thursday.” Tap that line in the transcript to hear the original words and double-check the date.

Choose **Record on phone** and follow the steps below to try real-time transcription with your own voice. If you need more time to set up a key, **Try without a device** shows sample conversations. These steps use λx 1.23.0.

## Do I need an API key?

| Goal | What you need |
| --- | --- |
| Record, play audio or import a clip from the [ESP32 project](ESP32.en.md) | No key. You can set up AI later. |
| Transcribe on the phone | Go to **Settings → AI services → Set up AI → Run on this phone**. Check which features your phone supports and download the model. Features that run on the phone need no external key. |
| Use OpenAI for transcription, translation or summaries | You need internet access and **your own OpenAI API key**. Enter it in λx yourself. The API provider bills for usage. |

**BYOK means “bring your own key.”** An API key is a secret code that identifies the account for requests λx sends to a service on your behalf. You can transcribe locally and use OpenAI for summaries and documents. When you choose an external service, it receives the audio or text needed for that feature. Get everyone's consent to record and to send any content to an external service.

**ChatGPT subscriptions and API usage have separate billing.** Signing in to ChatGPT does not connect λx to the API. Check your [API credit balance](https://platform.openai.com/account/billing) first. [How OpenAI bills for each service](https://help.openai.com/en/articles/9039756-managing-billing-for-chatgpt-and-the-api-platform)

![Compare playback, on-device AI and OpenAI](art/ai-en.svg)

<a id="openai"></a>

## 1. Create a key on the OpenAI website

Stop screen sharing before you create and enter the key yourself. Claude Code and Codex can prepare your board without it. Opening the site on your phone saves you from moving the key between devices.

1. Open [API keys on the OpenAI Platform](https://platform.openai.com/api-keys). Check that the address is **platform.openai.com**. Sign in or follow the prompts to create an account and finish setup.
2. Check your **organization and project**. The organization pays for usage. A project groups keys and activity. For a personal test, you can use the **Default project** in your own organization if available. If you see only a work account, ask your administrator first.
3. Open [Billing](https://platform.openai.com/account/billing) for the same organization. Check for available credits. If you have none and want to pay for usage, select **Add payment details** to add a payment method. If you already have one, look for **Buy credits** or **Add to credit balance**. For a one-time purchase, turn off **Use auto-reload** and review the amount before confirming. [Prepaid billing and automatic recharges](https://help.openai.com/en/articles/8264644-setting-up-and-managing-prepaid-api-billing)
4. Return to [API keys](https://platform.openai.com/api-keys) and select **+ Create new secret key**. If asked who owns the key, choose **You**. Give it a recognizable name such as `lx-phone` and check the selected project.
5. **Permissions** control what the key can do. Where possible, choose **Restricted** and allow only what you use. The connection test reads the model list (`GET /models`), transcription sends audio (`POST /audio/transcriptions`), and translation and summaries generate responses (`POST /responses`). **Read only** cannot run transcription or generate summaries. If offered, set an expiration date and a monthly spending limit suitable for your test. [OpenAI's illustrated permissions guide](https://help.openai.com/en/articles/9186755-managing-projects-in-the-api-platform)
6. Select **Create secret key**, then **Copy**. **You can only see the full key at creation.** If you lose it, delete that key and create another. [Creating and deleting a key](https://help.openai.com/en/articles/4936850-where-do-i-find-my-openai-api-key)

<a id="phone"></a>

## 2. Connect λx

<table>
<thead><tr>
  <th width="33.33%" align="center">AI services</th>
  <th width="33.33%" align="center">Set up AI</th>
  <th width="33.33%" align="center">Enter key</th>
</tr></thead>
<tbody><tr>
  <td><img src="screens/ai-overview-en.png" alt="AI services on first use" width="100%"></td>
  <td><img src="screens/ai-setup-en.png" alt="Choose OpenAI or on-device processing" width="100%"></td>
  <td><img src="screens/ai-key-en.png" alt="Empty OpenAI API key field with Test and Save" width="100%"></td>
</tr></tbody>
</table>

1. Exit the demo. Open **Settings → AI services → Set up AI → Enter OpenAI key**. If **Set up AI** is missing, select **OpenAI** under **Your services**. **Get a key** opens the site above.
2. Tap the clipboard icon in the **API key** field. Choose **Test** to check access to the model list, then tap **Save**. Read what the app will send and where. Tap **Agree** only if you accept. Copy something else to replace the key on your clipboard.
3. Under **Settings → AI services**, open **Transcription**, **Translation · titles** and **Tips · summaries · docs** to check where each task runs. For example, to send only summaries and related writing tasks to OpenAI, choose it for **Tips · summaries · docs** and check local support for the other features.
4. Choose **Transcription → Try with a sample**. This uses the selected service and may incur a charge. Once you see text, record a short sentence in your own voice. Open the clip in **Recordings → Transcript** to check the result. Review the project in [OpenAI Usage](https://platform.openai.com/analytics/usage).

**Protect your key.** Use a dedicated key on a device only you control. Keep it out of screenshots, chats, coding agents, support tickets, source code and firmware. OpenAI warns about the risk of deploying keys in mobile apps and recommends server-side storage for developers. If you prefer to keep keys off your phone, choose **Run on this phone**. [OpenAI key safety guidance](https://help.openai.com/en/articles/5112595-best-practices-for-api-key-safety)

<a id="help"></a>

## 3. Troubleshooting

| Symptom | What to check |
| --- | --- |
| No button to create a key | Check your project and permissions. Ask an organization administrator for access. Never borrow someone else's key. |
| Key rejected | Check whether you entered the name or a masked preview. Replace expired or deleted keys. |
| Test works but summaries fail | The test only checks the model list. Check the service and model under **Tips · summaries · docs**, the project's model access, key permissions and available credits. |
| Key exposed or no longer needed | Revoke it with the trash icon on [API keys](https://platform.openai.com/api-keys). In λx, choose **AI services → OpenAI → Delete saved key** as well. Removing the local copy leaves the issued key active. Review usage if it was exposed. |

[Record your voice on the ESP32](ESP32.en.md#record) · [Explore the app](../README.en.md)
