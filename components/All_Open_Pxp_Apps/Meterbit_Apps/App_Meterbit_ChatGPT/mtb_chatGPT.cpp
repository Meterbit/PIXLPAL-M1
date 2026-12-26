#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <dirent.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mtb_ntp.h"
#include "mtb_engine.h"
#include "mtb_text_scroll.h"
#include "mtb_audio.h"
#include <OpenAI.h>
#include "LittleFS.h"
#include "esp_heap_caps.h"
#include "my_secret_keys.h"
#include "mtb_app_tools.h"
#include "chatGPT_ui.h"

#define DEFAULT_MODEL "gpt-4o-mini"

//#define NUM_CHANNELS 1
#define REC_DURATION_SECONDS_MAX 15
#define REC_DURATION_BYTES_MAX 500000  // 15+ SECONDS, 16BIT, 16000HZ

static const char *TAG = "PIXP_CHAT_GPT";

struct psRamWavFileChatGPT{
    uint8_t* psRamFile_P;
    size_t psRamFile_Size;
};

EXT_RAM_BSS_ATTR int16_t *totalSampleBuffer = NULL;
EXT_RAM_BSS_ATTR int8_t recordingCountdown = 0;
EXT_RAM_BSS_ATTR TimerHandle_t chatPromptTimer_H = NULL;
EXT_RAM_BSS_ATTR TaskHandle_t micAudioListen_Task_H = NULL;
EXT_RAM_BSS_ATTR TaskHandle_t chatGPT_Task_H = NULL;
EXT_RAM_BSS_ATTR QueueHandle_t chatPrompt_Queue_H = NULL;
void micAudioListen_Task(void *);
void chatGPT_App_Task(void *);
void chatPrompt_TimerCallback(TimerHandle_t);

uint8_t *create_wav_in_psram(const int16_t *buffer, uint32_t numSamples, uint32_t sampleRate, size_t *wavSize);
//uint8_t* convertSamples2Wav(int16_t *audioSamples, int numSamples, size_t*);
void Listen_Process_Button(button_event_t);

EXT_RAM_BSS_ATTR static Mtb_ScrollText_t* humanSpeech;
EXT_RAM_BSS_ATTR static Mtb_ScrollText_t* aiResponse;

struct ChatGPT_Settings_t {
    char key[220];                  // OpenAI's keys are long
    char model[41];
    bool speak;
};

EXT_RAM_BSS_ATTR static ChatGPT_Settings_t settings;
EXT_RAM_BSS_ATTR static char typedQuestion[301];
static volatile bool questionWaiting = false, startAgain = false, forget = false;

EXT_RAM_BSS_ATTR Mtb_Services *mtb_Audio_Listening_Sv = new Mtb_Services(micAudioListen_Task, &micAudioListen_Task_H, "Aud listen Serv", 4096);
EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *chatGPT_App;
Mtb_Applications* chatGPT_App_GetInstance() {
    if (!chatGPT_App) chatGPT_App = new Mtb_Applications_StatusBar(chatGPT_App_Task, &chatGPT_Task_H, "chatGPT App", {8,0}, 6144);
    return chatGPT_App;
}
MTB_REGISTER_APP_WITH_UI(chatGPT_App, 8, 0, manifest, ui_api, nullptr)

//****************************************************************************************
static void showSettingsOnPage() {
  chatGPT_App->mtb_App_Set_State("speak", settings.speak);
  chatGPT_App->mtb_App_Set_State("model", String(settings.model));
  chatGPT_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));      // Never send a key back to the page
}

static void saveSettings() {
  mtb_Write_Nvs_Struct("chatGptSet", &settings, sizeof(settings));
  showSettingsOnPage();
}

static void askTyped(JsonDocument& command) {                   // app_command 0
  if(questionWaiting) return;                                   // The previous one has not been read yet
  strlcpy(typedQuestion, command["question"] | "", sizeof(typedQuestion));
  questionWaiting = typedQuestion[0] != 0;
}

static void setSpeak(JsonDocument& command) {                   // app_command 1. The volume is app_command 2.
  settings.speak = command["speak"] | true;
  saveSettings();
}

static void setModel(JsonDocument& command) {                   // app_command 3
  mtb_Copy_Key(settings.model, sizeof(settings.model), command["model"] | "");
  if(!settings.model[0]) strcpy(settings.model, DEFAULT_MODEL);
  saveSettings();
  startAgain = true;
}

static void forgetConversation(JsonDocument&) {                 // app_command 4
  forget = true;
}

static void setKey(JsonDocument& command) {                     // app_command 5
  mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
  saveSettings();
  startAgain = true;
}

//****************************************************************************************
static void answer(OpenAI_ChatCompletion& chat, const char* key, const String& question) {
  chatGPT_App->mtb_App_Set_State("status", "Thinking about: " + question);
  humanSpeech->mtb_Scroll_Active(STOP_SCROLL);
  humanSpeech->mtb_Scroll_This_Text(question);
  OpenAI_StringResponse result = chat.message(question);
  if(!result.length()){
    const char* error = result.error() ? result.error() : "There was no answer.";
    ESP_LOGE(TAG, "%s", error);
    chatGPT_App->mtb_App_Set_State("status", "OpenAI says: " + String(error));
    aiResponse->mtb_Scroll_Active(STOP_SCROLL);
    aiResponse->mtb_Scroll_This_Text("No answer. See the web page.");
    return;
  }
  String response = result.getAt(0);
  response.trim();
  chatGPT_App->mtb_App_Set_State("answer", response);
  chatGPT_App->mtb_App_Set_State("status", "Ready.");
  if(settings.speak && mtb_audioPlayer){
    mtb_audioPlayer->openAI_Key = key;
    mtb_audioPlayer->mtb_Openai_Speech("tts-1", response, "", "shimmer", "mp3", "1");
  }
  aiResponse->mtb_Scroll_Active(STOP_SCROLL);
  aiResponse->mtb_Scroll_This_Text(response);
}

void  chatGPT_App_Task(void* dApplication){
  Mtb_Applications *THIS_APP = (Mtb_Applications *) dApplication;

  settings = (ChatGPT_Settings_t){"", DEFAULT_MODEL, true};
  mtb_Read_Nvs_Struct("chatGptSet", &settings, sizeof(settings));
  questionWaiting = startAgain = forget = false;
  showSettingsOnPage();

  // The button uses these, so they are ready before the button is
  Mtb_ScrollText_t conn2Intnt(11, 55, 116, Terminal6x8, ORANGE_RED, 15, 20000, 1000);
  humanSpeech = new Mtb_ScrollText_t (11, 45, 116, Terminal6x8, CYAN, 25, 20000,  0);
  aiResponse = new Mtb_ScrollText_t(11, 55, 116, Terminal6x8, YELLOW, 15, 3, 0);
  if(chatPrompt_Queue_H == NULL) chatPrompt_Queue_H = xQueueCreate(3, sizeof(psRamWavFileChatGPT));
  if(chatPromptTimer_H == NULL) chatPromptTimer_H = xTimerCreate("chatPrompt Timer", pdMS_TO_TICKS(1000), true, NULL, chatPrompt_TimerCallback);
  if(totalSampleBuffer == NULL) totalSampleBuffer = (int16_t* ) heap_caps_malloc(REC_DURATION_BYTES_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

  THIS_APP->mtb_App_Set_EC11_Cb_Fns(Listen_Process_Button, mtb_Vol_Control_Encoder);
  THIS_APP->mtb_App_Set_Command_Fns(askTyped, setSpeak, mtb_Set_Volume, setModel, forgetConversation, setKey);
  THIS_APP->mtb_App_Init(mtb_Audio_Out_Sv, mtb_Audio_In_Sv);

  Mtb_FixedText_t chatGPT_Text(46, 19, Terminal10x17, WHITE);
  mtb_Draw_Local_Png({"/batIcons/openai.png", 12, 12});
  chatGPT_Text.mtb_Write_String("ChatGPT");
  mtb_Draw_Local_Png({"/batIcons/aiResp.png", 2, 45});
  mtb_Draw_Local_Png({"/batIcons/hmanSph.png", 2, 55});
  mtb_Panel_Draw_Rect(0, 43, 127, 63, PURPLE_NAVY);

  int shownVolume = -1;
  psRamWavFileChatGPT recordWavFile;
  while (THIS_APP_IS_ACTIVE == pdTRUE){
    startAgain = false;
    const char* key = mtb_Choose_Key(settings.key, openai_key);
    humanSpeech->mtb_Scroll_Active(STOP_SCROLL);
    if(!key[0]){
      humanSpeech->mtb_Scroll_This_Text("Add an OpenAI key on the web page.");
      THIS_APP->mtb_App_Set_State("status", "Add an OpenAI key below to start.");
      while(THIS_APP_IS_ACTIVE == pdTRUE && !startAgain){
        mtb_Show_Volume_On_Page(THIS_APP, shownVolume);
        delay(100);
      }
      continue;
    }

    OpenAI openai(key);
    OpenAI_ChatCompletion chat(openai);
    chat.setModel(settings.model);
    chat.setSystem("You are a helpful assistant. Answer in plain text and in a few sentences."); //Description of the required assistant
    chat.setMaxTokens(2048);          //The maximum number of tokens to generate in the completion.
    chat.setTemperature(0.2);         //float between 0 and 2. Higher value gives more random results.
    chat.setUser("PIXLPAL");          //A unique identifier representing your end-user, which can help OpenAI to monitor and detect abuse.

    OpenAI_AudioTranscription audioTranscription(openai);
    audioTranscription.setResponseFormat(OPENAI_AUDIO_RESPONSE_FORMAT_JSON);
    audioTranscription.setTemperature(0.2);  //float between 0 and 1. Higher value gives more random results.
    audioTranscription.setLanguage("en");

    if(!Mtb_Applications::internetConnectStatus){
      conn2Intnt.mtb_Scroll_This_Text("Awaiting internet connection...", GREEN_LIZARD);
      while(!Mtb_Applications::internetConnectStatus && THIS_APP_IS_ACTIVE == pdTRUE && !startAgain) delay(100);
      conn2Intnt.mtb_Scroll_Active(STOP_SCROLL);
    }
    if(THIS_APP_IS_ACTIVE != pdTRUE || startAgain) continue;
    humanSpeech->mtb_Scroll_This_Text("Press the knob and speak.");
    THIS_APP->mtb_App_Set_State("status", "Ready.");

    while (THIS_APP_IS_ACTIVE == pdTRUE && !startAgain && Mtb_Applications::internetConnectStatus){
      mtb_Show_Volume_On_Page(THIS_APP, shownVolume);
      if(forget){
        forget = false;
        chat.clearConversation();
      }
      if(questionWaiting){
        String question = typedQuestion;
        questionWaiting = false;
        answer(chat, key, question);
      }
      if(xQueueReceive(chatPrompt_Queue_H, &recordWavFile, pdMS_TO_TICKS(50)) != pdTRUE) continue;
      String question;
      if(recordWavFile.psRamFile_P) question = audioTranscription.file(recordWavFile.psRamFile_P, recordWavFile.psRamFile_Size, OPENAI_AUDIO_INPUT_FORMAT_WAV);
      heap_caps_free(recordWavFile.psRamFile_P);
      if(question.length()) answer(chat, key, question);
      else {
        THIS_APP->mtb_App_Set_State("status", "The question was not understood, or OpenAI refused the key.");
        humanSpeech->mtb_Scroll_This_Text("Not understood. Press the knob and speak.");
      }
    }
    chat.clearConversation();
  }

  // Memory Cleanup Starts Here.
  mtb_Audio_Listening_Sv->service_is_Running = pdFALSE;
  for(int i = 0; i < 40 && micAudioListen_Task_H != NULL; i++) delay(50);      // It uses the memory freed below
  while(xQueueReceive(chatPrompt_Queue_H, &recordWavFile, 0) == pdTRUE) heap_caps_free(recordWavFile.psRamFile_P);
  free(totalSampleBuffer); totalSampleBuffer = NULL;
  vQueueDelete(chatPrompt_Queue_H); chatPrompt_Queue_H = NULL;
  xTimerDelete(chatPromptTimer_H, 0); chatPromptTimer_H = NULL;
  conn2Intnt.mtb_Scroll_Active(STOP_SCROLL);
  aiResponse->mtb_Scroll_Active(STOP_SCROLL);
  humanSpeech->mtb_Scroll_Active(STOP_SCROLL);

  delete humanSpeech; humanSpeech = nullptr;
  delete aiResponse; aiResponse = nullptr;

  mtb_Delete_This_App(THIS_APP);
}

void Listen_Process_Button(button_event_t button_Data){
    switch (button_Data.type){
    case BUTTON_RELEASED:       
    break;

    case BUTTON_PRESSED:
    if(!mtb_Choose_Key(settings.key, openai_key)[0]) break;     // The app is asking for a key
    if(Mtb_Applications::internetConnectStatus == true){
       if(*(mtb_Audio_Listening_Sv->serviceT_Handle_ptr) == NULL){
        mtb_Dac_Or_Mic_Status(OFF_DAC_N_MIC); 
        xTimerStart(chatPromptTimer_H, 0);
        aiResponse->mtb_Scroll_Active(STOP_SCROLL);
        humanSpeech->mtb_Scroll_Active(STOP_SCROLL);
        mtb_Launch_This_Service(mtb_Audio_Listening_Sv);
        recordingCountdown = REC_DURATION_SECONDS_MAX;
        mtb_Draw_Local_Png({"/batIcons/micRec.png", 2, 45});
      } else {
        xTimerStop(chatPromptTimer_H, 0);
        mtb_Dac_Or_Mic_Status(OFF_DAC_N_MIC);
        mtb_Audio_Listening_Sv->service_is_Running = pdFALSE;
        mtb_Draw_Local_Png({"/batIcons/aiResp.png", 2, 45});
      }} else {
      statusBarNotif.mtb_Scroll_This_Text("NO INTERNET CONNECTION. TRY AGAIN LATER.", ORANGE);
      }
      break;

    case BUTTON_PRESSED_LONG:
    break;

    case BUTTON_CLICKED:
    //ESP_LOGI(TAG, "Button Clicked: %d Times\n",button_Data.count);
    switch (button_Data.count){
    case 1:
        break;
    case 2:
        forget = true;
        aiResponse->mtb_Scroll_This_Text("Conversation cleared.");
        break;
    case 3:
        break;
    default:
        break;
    }
        break;
    default:
    break;
  }
}

// WAV file header structure
typedef struct {
    char chunkID[4];     // "RIFF"
    uint32_t chunkSize;  // Size of the whole file minus 8 bytes
    char format[4];      // "WAVE"
    char subChunk1ID[4]; // "fmt "
    uint32_t subChunk1Size; // 16 for PCM
    uint16_t audioFormat;   // PCM = 1
    uint16_t numChannels;   // Mono = 1
    uint32_t sampleRate;    // Sample rate
    uint32_t byteRate;      // SampleRate * NumChannels * BitsPerSample/8
    uint16_t blockAlign;    // NumChannels * BitsPerSample/8
    uint16_t bitsPerSample; // Bits per sample
    char subChunk2ID[4];    // "data"
    uint32_t subChunk2Size; // NumSamples * NumChannels * BitsPerSample/8
} WAVHeader;

//######################################################################################### */
void micAudioListen_Task(void* d_Service){	// Consider using hardware timer for updating this function to save processor space/time.
	Mtb_Services *thisServ = (Mtb_Services *)d_Service;
  psRamWavFileChatGPT recWave;
  Mtb_FixedText_t recordingVoice(11, 45, Terminal6x8);
  uint32_t wavSize;
  int totalSamples = 0;
  recordingVoice.mtb_Write_Colored_String("Listening...", LEMON);
  mtb_Dac_Or_Mic_Status(ON_MIC);
  while (MTB_SERV_IS_ACTIVE == pdTRUE && xTimerIsTimerActive(chatPromptTimer_H) == pdTRUE){
		if(xSemaphoreTake(audio_In_Data_Collected_Sem_H, pdMS_TO_TICKS(5))){
    AudioSamplesTransport.audioSampleLength_bytes /= 2;
    for (uint16_t i = 0; i < AudioSamplesTransport.audioSampleLength_bytes && totalSamples < REC_DURATION_BYTES_MAX / 2; i++){
      totalSampleBuffer[totalSamples++] = AudioSamplesTransport.audioBuffer[i];
      //ESP_LOGI(TAG, "Samp Recvd\n");
      }
    }
  }
  recordingVoice.mtb_Write_Colored_String("Processing...", GREEN);
  mtb_Draw_Local_Png({"/batIcons/aiResp.png", 2, 45});
  recWave.psRamFile_P = create_wav_in_psram(totalSampleBuffer, totalSamples, SAMPLE_RATE, &(recWave.psRamFile_Size));
  xQueueSend(chatPrompt_Queue_H, &recWave, pdTICKS_TO_MS(250));

  mtb_Delete_This_Service(thisServ);
  }
//######################################################################################### */

void chatPrompt_TimerCallback(TimerHandle_t chatPrompt){
  //String number = String(--recordingCountdown);

  if(recordingCountdown --> 0){
    //recordCountdownText.mtb_Write_Colored_String(number.c_str(), LEMON);
    if(recordingCountdown % 2){
      mtb_Draw_Local_Png({"/batIcons/micRec.png", 2, 45});
    } 
    else {
      mtb_Draw_Local_Png({"/batIcons/wipe7x7.png", 2,45});
    }
  } else{
    mtb_Audio_Listening_Sv->service_is_Running = pdFALSE;
    mtb_Dac_Or_Mic_Status(OFF_DAC_N_MIC);
    xTimerStop(chatPromptTimer_H, 0);
  }
}

//######################################################################################### */

// Function to generate a WAV header
WAVHeader generate_wav_header(uint32_t numSamples) {
    WAVHeader header;

    memcpy(header.chunkID, "RIFF", 4);
    header.chunkSize = 36 + numSamples * 2;  // 2 bytes per sample
    memcpy(header.format, "WAVE", 4);
    memcpy(header.subChunk1ID, "fmt ", 4);
    header.subChunk1Size = 16;
    header.audioFormat = 1;  // PCM
    header.numChannels = 1;  // Mono
    header.sampleRate = SAMPLE_RATE;
    header.byteRate = SAMPLE_RATE * 2;  // SampleRate * NumChannels * BitsPerSample/8
    header.blockAlign = 2;  // NumChannels * BitsPerSample/8
    header.bitsPerSample = 16;  // 16 bits
    memcpy(header.subChunk2ID, "data", 4);
    header.subChunk2Size = numSamples * 2;  // NumSamples * NumChannels * BitsPerSample/8

    return header;
}

// Function to create a WAV file in PSRAM
uint8_t* create_wav_in_psram(const int16_t* buffer, uint32_t numSamples, uint32_t sampleRate, size_t* wavSize) {
    // Calculate the total size of the WAV file
    uint32_t totalSize = sizeof(WAVHeader) + numSamples * sizeof(int16_t);

    // Allocate memory in PSRAM
    uint8_t* wavFile = (uint8_t*) heap_caps_malloc(totalSize, MALLOC_CAP_SPIRAM);
    if (!wavFile) {
        ESP_LOGI(TAG, "Failed to allocate PSRAM for WAV file.\n");
        return NULL;
    }

    // Generate WAV header
    WAVHeader dHeader = generate_wav_header(numSamples);

    // Copy header and audio samples to the WAV file buffer
    memcpy(wavFile, &dHeader, sizeof(WAVHeader));
    memcpy(wavFile + sizeof(WAVHeader), buffer, numSamples * sizeof(int16_t));

    // Set the output WAV file size
    *wavSize = totalSize;

    return wavFile;
}
