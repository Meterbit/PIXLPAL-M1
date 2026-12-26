#include <Arduino.h>
#include "mtb_nvs.h"
#include "mtb_audio.h"
#include "mtb_engine.h"
#include "mtb_app_tools.h"
#include "audioSpectrum_ui.h"

EXT_RAM_BSS_ATTR TaskHandle_t audSpecAnalyzer_Task_H = NULL;
void audSpecAnalyzer_App_Task(void *dApplication);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *audSpecAnalyzer_App;
Mtb_Applications* audSpecAnalyzer_App_GetInstance() {
    if (!audSpecAnalyzer_App) audSpecAnalyzer_App = new Mtb_Applications_FullScreen(audSpecAnalyzer_App_Task, &audSpecAnalyzer_Task_H, "Audio Spectr", {9,2}, 6144);
    return audSpecAnalyzer_App;
}
MTB_REGISTER_APP_WITH_UI(audSpecAnalyzer_App, 9, 2, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
  audSpecAnalyzer_App->mtb_App_Set_State("bands", audioSpecVisual_Set.noOfBands);
  audSpecAnalyzer_App->mtb_App_Set_State("random", audioSpecVisual_Set.showRandom != 0);
  audSpecAnalyzer_App->mtb_App_Set_State("seconds", audioSpecVisual_Set.randomInterval);
}

static void settingsChanged() {
  mtb_Write_Nvs_Struct("audioSpecSet", &audioSpecVisual_Set, sizeof(AudioSpectVisual_Set_t));
  showSettingsOnPage();
  audSpecAnalyzer_App->elementRefresh = true;
}

static void updateTimer() {
  if(showRandomPatternTimer_H == NULL) return;
  if(audioSpecVisual_Set.showRandom) xTimerChangePeriod(showRandomPatternTimer_H, pdMS_TO_TICKS(audioSpecVisual_Set.randomInterval * 1000), 0);    // This starts it too
  else xTimerStop(showRandomPatternTimer_H, 0);
}

static void setPattern(JsonDocument& command) {                 // app_command 0
  audioSpecVisual_Set.selectedPattern = constrain(command["pattern"] | 0, 0, NO_OF_AUDSPEC_PATTERNS - 1);
  settingsChanged();
}

static void setBands(JsonDocument& command) {                   // app_command 1
  int bands = command["bands"] | 32;
  if(bands != 8 && bands != 16 && bands != 24 && bands != 32 && bands != 64) return;
  audioSpecVisual_Set.noOfBands = bands;
  settingsChanged();
}

static void setRandom(JsonDocument& command) {                  // app_command 2
  audioSpecVisual_Set.showRandom = command["random"] | false;
  updateTimer();
  settingsChanged();
}

static void setSeconds(JsonDocument& command) {                 // app_command 3
  audioSpecVisual_Set.randomInterval = constrain(command["seconds"] | 4, 2, 120);
  updateTimer();
  settingsChanged();
}

static void onButton(button_event_t button_Data){
  if(button_Data.type != BUTTON_PRESSED) return;
  audioSpecVisual_Set.selectedPattern = (audioSpecVisual_Set.selectedPattern + 1) % NO_OF_AUDSPEC_PATTERNS;
  settingsChanged();
}

//****************************************************************************************
void audSpecAnalyzer_App_Task(void* dApplication){
  Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

  initAudioVisualPattern();             // Reads the settings too
  showSettingsOnPage();
  updateTimer();

  THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
  THIS_APP->mtb_App_Set_Command_Fns(setPattern, setBands, setRandom, setSeconds);
  THIS_APP->mtb_App_Init(mtb_Audio_In_Sv);

  delay(200);                           // Lets the microphone service create what it needs
  mtb_Dac_Or_Mic_Status(ON_MIC);
  int shownPattern = -1;
  while (THIS_APP_IS_ACTIVE == pdTRUE){
    if(THIS_APP->elementRefresh){
      THIS_APP->elementRefresh = false;
      mtb_Panel_Clear_Screen();
    }
    if(shownPattern != audioSpecVisual_Set.selectedPattern){    // The timer and the button change it too
      shownPattern = audioSpecVisual_Set.selectedPattern;
      THIS_APP->mtb_App_Set_State("pattern", shownPattern);
    }
    if(xSemaphoreTake(audio_In_Data_Collected_Sem_H, pdMS_TO_TICKS(50)) == pdTRUE) audioVisualizer();
  }
  mtb_Dac_Or_Mic_Status(OFF_DAC_N_MIC);
  deInitAudioVisualPattern();

  mtb_Delete_This_App(THIS_APP);
}
