#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_text_scroll.h"
#include "mtb_audio.h"
#include "mtb_app_tools.h"
#include "internetRadio_ui.h"

static const char TAG[] = "INTERNET_RADIO";

struct RadioStation_t {
  char stationName[100];
  char streamLink[1000];
  int serialNumber;
};

EXT_RAM_BSS_ATTR static RadioStation_t currentRadioStation;

EXT_RAM_BSS_ATTR TaskHandle_t internet_Radio_Task_H = NULL;
void internetRadio_App_Task(void *dApplication);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *internetRadio_App;
Mtb_Applications* internetRadio_App_GetInstance() {
    if (!internetRadio_App) internetRadio_App = new Mtb_Applications_StatusBar(internetRadio_App_Task, &internet_Radio_Task_H, "Int Rad Task", {9,0}, 6144);
    return internetRadio_App;
}
MTB_REGISTER_APP_WITH_UI(internetRadio_App, 9, 0, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
  internetRadio_App->mtb_App_Set_State("station", String(currentRadioStation.stationName) + "|" + currentRadioStation.streamLink);
  internetRadio_App->mtb_App_Set_State("link", String(currentRadioStation.streamLink));
}

static void changeStation(const char* name, size_t nameLength, const char* link) {
  if(strncmp(link, "http://", 7) != 0 && strncmp(link, "https://", 8) != 0){
    internetRadio_App->mtb_App_Set_State("status", "The stream's address must start with http:// or https://");
    return;
  }
  strlcpy(currentRadioStation.stationName, name, min(nameLength + 1, sizeof(currentRadioStation.stationName)));
  strlcpy(currentRadioStation.streamLink, link, sizeof(currentRadioStation.streamLink));
  mtb_Write_Nvs_Struct("currentRadSta", &currentRadioStation, sizeof(currentRadioStation));
  showSettingsOnPage();
  internetRadio_App->elementRefresh = true;
}

static void setStation(JsonDocument& command) {                 // app_command 0. The value is "Name|stream address".
  const char* station = command["station"] | "";
  const char* link = strchr(station, '|');
  if(link) changeStation(station, link - station, link + 1);
}

static void setLink(JsonDocument& command) {                    // app_command 1
  String link = command["link"] | "";
  link.trim();
  changeStation("My station", 10, link.c_str());
}

//****************************************************************************************
void internetRadio_App_Task(void* dApplication){
  Mtb_Applications *THIS_APP = (Mtb_Applications *) dApplication;

  currentRadioStation = (RadioStation_t){"Naija Hits", "https://stream.zeno.fm/thbqnu2wvmzuv", 1};
  mtb_Read_Nvs_Struct("currentRadSta", &currentRadioStation, sizeof(currentRadioStation));
  showSettingsOnPage();

  THIS_APP->mtb_App_Set_EC11_Cb_Fns(buttonDoNothing, mtb_Vol_Control_Encoder);
  THIS_APP->mtb_App_Set_Command_Fns(setStation, setLink, mtb_Set_Volume);
  THIS_APP->mtb_App_Init(mtb_Audio_Out_Sv);

  EXT_RAM_BSS_ATTR static AudioTextTransfer_T text;
  Mtb_ScrollText_t stationLine(11, 46, 116, Terminal6x8, CYAN, 15, 20000, 20000);
  Mtb_ScrollText_t titleLine(11, 55, 116, Terminal6x8, YELLOW, 30, 20000, 5000);
  int shownVolume = -1;

  Mtb_FixedText_t internet_Text(6, 14, Terminal8x12, FLORAL_WHITE), radio_Text(14, 28, Terminal8x12, FLORAL_WHITE);
  internet_Text.mtb_Write_String("Internet");
  radio_Text.mtb_Write_String("Radio");
  mtb_Draw_Local_Png({"/batIcons/fmRadio.png", 68, 10});
  mtb_Draw_Local_Png({"/batIcons/radStation.png", 2, 46});
  mtb_Draw_Local_Png({"/batIcons/radStrmTitle.png", 2, 55});
  mtb_Panel_Draw_Rect(0, 44, 127, 63, PURPLE_NAVY);

  auto showTitle = [&](const char* message, uint16_t color){
    titleLine.mtb_Scroll_Active(STOP_SCROLL);
    titleLine.mtb_Scroll_This_Text(message, color);
  };

  while(THIS_APP_IS_ACTIVE == pdTRUE){
    THIS_APP->elementRefresh = false;
    String name = currentRadioStation.stationName;
    stationLine.mtb_Scroll_Active(STOP_SCROLL);
    stationLine.mtb_Scroll_This_Text(name, CYAN);

    mtb_Dac_Or_Mic_Status(OFF_DAC_N_MIC);                       // Ends the previous station
    showTitle("Waiting for the internet...", GREEN_LIZARD);
    if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;
    // The audio service makes these when it starts
    while((audio == nullptr || mtb_audioPlayer == nullptr || audioTextInfo_Q == NULL) && THIS_APP_IS_ACTIVE == pdTRUE) delay(100);
    if(THIS_APP_IS_ACTIVE != pdTRUE) break;

    showTitle("Connecting...", ORANGE_RED);
    THIS_APP->mtb_App_Set_State("status", "Connecting to " + name + "...");
    xQueueReset(audioTextInfo_Q);
    if(!mtb_audioPlayer->mtb_ConnectToHost(currentRadioStation.streamLink)){
      if(THIS_APP->elementRefresh || THIS_APP_IS_ACTIVE != pdTRUE) continue;
      ESP_LOGW(TAG, "No connection to the station");
      showTitle("No answer. Trying again...", ORANGE_RED);
      THIS_APP->mtb_App_Set_State("status", name + " does not answer. Trying again. You can also choose another station.");
      mtb_App_Wait(THIS_APP, 5000);
      continue;
    }
    showTitle("Playing", LEMON_MERINGUE);
    THIS_APP->mtb_App_Set_State("status", name);

    while(Mtb_Applications::internetConnectStatus && mic_OR_dac == ON_DAC && mtb_App_Wait(THIS_APP, 100)){
      mtb_Show_Volume_On_Page(THIS_APP, shownVolume);
      while(xQueueReceive(audioTextInfo_Q, &text, 0) == pdTRUE){
        if(!text.Audio_Text_Data[0]) continue;
        if(text.Audio_Text_type == AUDIO_SHOW_STATION){
          stationLine.mtb_Scroll_Active(STOP_SCROLL);
          stationLine.mtb_Scroll_This_Text(text.Audio_Text_Data, CYAN);
        } else if(text.Audio_Text_type == AUDIO_SHOWS_STREAM_TITLE){
          showTitle(text.Audio_Text_Data, YELLOW);
          THIS_APP->mtb_App_Set_State("status", name + ": " + text.Audio_Text_Data);
        }
      }
    }
  }

  stationLine.mtb_Scroll_Active(STOP_SCROLL);
  titleLine.mtb_Scroll_Active(STOP_SCROLL);
  mtb_Delete_This_App(THIS_APP);
}
