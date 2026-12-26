/**
 * @file chatGPT_ui.h
 * @brief The ChatGPT app's controls on the web page.
 */
#ifndef CHAT_GPT_UI_H
#define CHAT_GPT_UI_H

static const char* manifest = R"json(
{
  "name": "ChatGPT",
  "about": "Ask by voice: press the knob, speak, and press again. The answer is spoken and shown. Needs an OpenAI key with credit.",
  "author": "Meterbit",
  "version": "2.0"
}
)json";

static const char* ui_api = R"json(
{
  "widgets": [
    {
      "type": "writeup",
      "title": "Status",
      "state": "status",
      "body": "..."
    },
    {
      "type": "textField",
      "title": "Ask by typing",
      "maxLength": 300,
      "emptyHint": "Type a question",
      "buttonLabel": "Ask",
      "command": { "app_command": 0, "args": ["question"] }
    },
    {
      "type": "writeup",
      "title": "Answer",
      "state": "answer",
      "body": "The last answer shows here."
    },
    {
      "type": "switch",
      "title": "Speak the answers",
      "state": "speak",
      "default": true,
      "command": { "app_command": 1, "args": ["speak"] }
    },
    {
      "type": "slider",
      "title": "Volume",
      "state": "volume",
      "min": 0,
      "max": 21,
      "step": 1,
      "default": 10,
      "suffix": "",
      "command": { "app_command": 2, "args": ["volume"] }
    },
    {
      "type": "textField",
      "title": "Model",
      "state": "model",
      "maxLength": 40,
      "emptyHint": "gpt-4o-mini",
      "command": { "app_command": 3, "args": ["model"] }
    },
    { "type": "borderButton", "label": "Forget the conversation", "command": {"app_command": 4} },
    {
      "type": "textField",
      "title": "API key",
      "state": "hasKey",
      "obscureText": true,
      "maxLength": 200,
      "emptyHint": "Paste the key here",
      "filledHint": "Saved. Paste a new key to replace it.",
      "command": { "app_command": 5, "args": ["key"] }
    },
    {
      "type": "richTextBlock",
      "title": "Where to get the key",
      "blocks": [
        {
          "type": "bullet",
          "spans": [
            { "text": "Open an account at " },
            { "text": "platform.openai.com", "link": "https://platform.openai.com/api-keys" }
          ]
        },
        { "type": "bullet", "text": "Copy the key from your account's page." },
        {
          "type": "bullet",
          "text": "Paste it above and press Save. It stays on this device and is never shown again."
        }
      ]
    }
  ],
  "toasts": [
    { "when": {"app_command": 0}, "text": "Asking" },
    { "when": {"app_command": 4}, "text": "Forgotten" },
    { "when": {"app_command": 5}, "text": "Key saved" }
  ]
}
)json";

#endif
