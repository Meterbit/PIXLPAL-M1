#include <Arduino.h>
#include <ArduinoJson.h>
#include <time.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_text_scroll.h"
#include "mtb_app_tools.h"
#include "my_secret_keys.h"
#include "liveFootball_ui.h"

// What is asked from API-Football
#define FIXTURES    0
#define STANDINGS   1
#define LIVE        2

// How long one answer is shown before asking again. A free key allows 100 requests a day.
#define LIVE_MINUTES        3
#define FIXTURES_MINUTES    30
#define STANDINGS_MINUTES   60

static const char TAG[] = "LIVE_FOOTBALL";

struct Football_Settings_t {
    uint16_t league;            // Its id at API-Football
    uint8_t view;               // 0: matches, 1: table
    char key[100];
};

EXT_RAM_BSS_ATTR static Football_Settings_t settings;

EXT_RAM_BSS_ATTR TaskHandle_t liveFootball_Task_H = NULL;
void liveFootball_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *liveFootbalScores_App;
Mtb_Applications* liveFootbalScores_App_GetInstance() {
    if (!liveFootbalScores_App) liveFootbalScores_App = new Mtb_Applications_StatusBar(liveFootball_App_Task, &liveFootball_Task_H, "Live Football", {5,0}, 12288);
    return liveFootbalScores_App;
}
MTB_REGISTER_APP_WITH_UI(liveFootbalScores_App, 5, 0, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    liveFootbalScores_App->mtb_App_Set_State("league", settings.league);
    liveFootbalScores_App->mtb_App_Set_State("view", settings.view);
    liveFootbalScores_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));      // Never send a key back to the page
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("footballSet", &settings, sizeof(settings));
    showSettingsOnPage();
    liveFootbalScores_App->elementRefresh = true;
}

static void setLeague(JsonDocument& command) {                  // app_command 0
    settings.league = constrain(command["league"] | 39, 1, 9999);
    settingsChanged();
}

static void setView(JsonDocument& command) {                    // app_command 1
    settings.view = constrain(command["view"] | 0, 0, 1);
    settingsChanged();
}

static void setKey(JsonDocument& command) {                     // app_command 2
    mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
    settingsChanged();
}

//****************************************************************************************
// Asking API-Football
static bool playsWithinOneYear(uint16_t league) {
    for(uint16_t id : {1, 4, 6, 71, 98, 128, 253}) if(id == league) return true;
    return false;
}

// Most seasons start in the summer and are named after that year: May 2026 is in season 2025
static int currentSeason(uint16_t league) {
    time_t now = time(nullptr);
    struct tm date;
    localtime_r(&now, &date);
    int year = date.tm_year + 1900;
    return date.tm_mon < 6 && !playsWithinOneYear(league) ? year - 1 : year;
}

// Returns the HTTP status. The service answers 200 even to a wrong key, so its own errors are in "problem".
static int request(uint8_t type, const char* key, SpiRamJsonDocument& doc, String& problem) {
    char url[150];
    if(type == LIVE) snprintf(url, sizeof(url), "https://v3.football.api-sports.io/fixtures?live=all&league=%u", settings.league);
    else snprintf(url, sizeof(url), "https://v3.football.api-sports.io/%s?league=%u&season=%d%s", type == STANDINGS ? "standings" : "fixtures",
                  settings.league, currentSeason(settings.league), type == FIXTURES ? "&next=10" : "");
    ESP_LOGI(TAG, "Asking for %s", url);
    int status = mtb_Get_Json(url, doc, "x-apisports-key", key);
    problem = status == 200 ? "" : mtb_Http_Problem(status);
    for(JsonPair error : doc["errors"].as<JsonObject>()){
        problem = "API-Football says: " + String(error.value() | "the request was refused");
        break;
    }
    return status;
}

//****************************************************************************************
// Drawing
static void wipeFixtureLogos(void) {
    mtb_Panel_Fill_Rect(0, 22, 36, 54, BLACK);
    mtb_Panel_Fill_Rect(51, 22, 87, 54, BLACK);
}

static void wipeLiveLogos(void) {
    mtb_Panel_Fill_Rect(0, 11, 42, 53, BLACK);
    mtb_Panel_Fill_Rect(86, 11, 127, 53, BLACK);
}

// National teams get their country's flag, clubs their logo
static void drawTeamLogos(JsonObject match, bool live) {
    String home = match["teams"]["home"]["name"] | "", away = match["teams"]["away"]["name"] | "";
    String homeFlag = mtb_Get_Flag_Url_By_Country_Name(home, "flag_1x1"), awayFlag = mtb_Get_Flag_Url_By_Country_Name(away, "flag_1x1");
    Mtb_OnlineImage_t images[2];
    ImgWipeFn_ptr wipe = live ? wipeLiveLogos : wipeFixtureLogos;

    if(homeFlag.length() && awayFlag.length()){
        images[0] = {homeFlag.c_str(), (uint16_t)(live ? 4 : 1), (uint16_t)(live ? 12 : 22), 2};
        images[1] = {awayFlag.c_str(), (uint16_t)(live ? 86 : 52), (uint16_t)(live ? 12 : 22), 2};
        mtb_Download_Multi_Svg(images, 2);
        mtb_Draw_Multi_Svg(2, wipe);
        return;
    }

    const char* logos[2] = {match["teams"]["home"]["logo"] | "", match["teams"]["away"]["logo"] | ""};
    if(!logos[0][0] || !logos[1][0]) return wipe();
    for(auto& logo : logos) if(strstr(logo, "/teams/66.png")) logo = "https://raw.githubusercontent.com/BoltSwith/PublicFiles/main/CountryFlags/aston-villa.png";
    images[0] = {logos[0], (uint16_t)(live ? 6 : 2), (uint16_t)(live ? 15 : 22), 5};
    images[1] = {logos[1], (uint16_t)(live ? 88 : 53), (uint16_t)(live ? 15 : 22), 5};
    mtb_Download_Multi_Png(images, 2);
    mtb_Draw_Multi_Png(2, wipe);
}

// The functions below show every match or team once. They return false if the app must stop or a setting changed.
static bool showLiveMatches(Mtb_Applications* THIS_APP, SpiRamJsonDocument& doc, Mtb_ScrollText_t& more) {
    Mtb_CentreText_t score(63, 29, Terminal10x16, WHITE), minute(63, 46, Terminal6x8, CYAN);
    for(JsonObject match : doc["response"].as<JsonArray>()){
        drawTeamLogos(match, true);
        JsonObject status = match["fixture"]["status"];
        String time = String(status["short"] | "") + "  " + String(status["elapsed"] | 0) + "'";
        if(!status["extra"].isNull()) time += "+" + String(status["extra"] | 0);
        score.mtb_Write_String(String(match["goals"]["home"] | 0) + "-" + String(match["goals"]["away"] | 0));
        minute.mtb_Write_String(time);

        if(!more.mtb_Scroll_Active()){
            more.mtb_Scroll_This_Text(String(match["teams"]["home"]["name"] | "") + " vs " + String(match["teams"]["away"]["name"] | ""), GREEN);
            more.mtb_Scroll_This_Text(String(match["league"]["name"] | "") + " (" + String(match["league"]["round"] | "") + ")", CYAN);
            JsonArray events = match["events"];
            int skip = max((int)events.size() - 6, 0);          // Only the latest ones, as few texts can wait their turn
            for(JsonObject event : events)
                if(skip-- <= 0) more.mtb_Scroll_This_Text(String(event["time"]["elapsed"] | 0) + "' " + String(event["team"]["name"] | "") + ": " + String(event["player"]["name"] | "") + " - " + String(event["detail"] | ""), YELLOW);
        }
        if(!mtb_App_Wait(THIS_APP, 15000)) return false;
    }
    return true;
}

static bool showFixtures(Mtb_Applications* THIS_APP, SpiRamJsonDocument& doc, Mtb_ScrollText_t& more) {
    Mtb_CentreText_t title(63, 15, Terminal6x8, BLACK, TEAL), number(107, 27, Terminal6x8, BLUE_GRAY), date(107, 37, Terminal4x6, GREEN_LIZARD), hour(107, 47, Terminal6x8, CYAN), versus(43, 37, Terminal6x8, ASH_GRAY);
    JsonArray matches = doc["response"];
    int index = 0;
    for(JsonObject match : matches){
        drawTeamLogos(match, false);
        time_t time = match["fixture"]["timestamp"] | 0;
        title.mtb_Write_String(String(match["league"]["name"] | "").substring(0, 21));
        number.mtb_Write_String(String(++index) + "/" + String(matches.size()));
        date.mtb_Write_String(mtb_Format_Date_From_Timestamp(time));
        hour.mtb_Write_String(mtb_Format_Time_From_Timestamp(time));
        versus.mtb_Write_String("vs");

        more.mtb_Scroll_Active(STOP_SCROLL);
        more.mtb_Scroll_This_Text(String(match["teams"]["home"]["name"] | "") + " vs " + String(match["teams"]["away"]["name"] | ""), GREEN);
        more.mtb_Scroll_This_Text(match["fixture"]["venue"]["name"] | "Unknown venue", PINK);
        if(!mtb_App_Wait(THIS_APP, 8000)) return false;
    }
    return true;
}

static bool showStandings(Mtb_Applications* THIS_APP, SpiRamJsonDocument& doc) {
    static const int ROWS = 4;
    Mtb_CentreText_t title(63, 15, Terminal6x8, BLACK, TURTLE_GREEN);
    JsonArray groups = doc["response"][0]["league"]["standings"];
    for(JsonVariant groupValue : groups){
        JsonArray group = groupValue;
        title.mtb_Write_String(mtb_Plain_Text(group[0]["group"] | "").substring(0, 21));
        int teams = group.size();
        for(int first = 0; first < teams; first += ROWS){
            for(int row = 0; row < ROWS; row++){
                int y = 23 + row * 11;
                mtb_Panel_Fill_Rect(0, y, 127, y + 7, BLACK);
                if(first + row >= teams) continue;
                JsonObject team = group[first + row];
                Mtb_FixedText_t rank(2, y, Terminal6x8, YELLOW_CRAYOLA), name(17, y, Terminal6x8, GREEN_LIZARD), points(110, y, Terminal6x8, WHITE);
                rank.mtb_Write_String(String(team["rank"] | 0));
                name.mtb_Write_String(mtb_Plain_Text(team["team"]["name"] | "").substring(0, 15));
                points.mtb_Write_String(String(team["points"] | 0));
            }
            if(!mtb_App_Wait(THIS_APP, 7500)) return false;
        }
    }
    return true;
}

static void drawBackground(uint8_t type) {
    uint16_t lineColor = mtb_Panel_Color565(35, 35, 35);
    mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
    if(type == FIXTURES){
        mtb_Panel_Fill_Rect(0, 10, 127, 20, TEAL);
        mtb_Panel_Draw_VLine(88, 22, 54, lineColor);
    } else if(type == STANDINGS){
        mtb_Panel_Fill_Rect(0, 10, 127, 20, TURTLE_GREEN);
        for(int y : {31, 42, 53}) mtb_Panel_Draw_HLine(y, 0, 128, lineColor);
    }
}

//****************************************************************************************
void liveFootball_App_Task(void *dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (Football_Settings_t){39, 0, ""};
    mtb_Read_Nvs_Struct("footballSet", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setLeague, setView, setKey);
    THIS_APP->mtb_App_Init();

    Mtb_ScrollText_t more(0, 55, 128, Terminal6x8, WHITE, 10, 1);
    SpiRamJsonDocument doc(150 * 1024);

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        const char* key = mtb_Choose_Key(settings.key, api_fooball_token_key);
        if(!key[0]){
            mtb_App_Show_Message(THIS_APP, "FOOTBALL NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add an API-Football key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        mtb_App_Show_Message(THIS_APP, "GETTING THE MATCHES");
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        String problem;
        uint8_t type = settings.view == 1 ? STANDINGS : LIVE;
        int status = request(type, key, doc, problem);
        if(type == LIVE && problem.isEmpty() && doc["response"].size() == 0){
            type = FIXTURES;
            status = request(type, key, doc, problem);
        }
        if(problem.length() || doc["response"].size() == 0){
            THIS_APP->mtb_App_Set_State("status", problem.length() ? problem : String("There is nothing to show for this league now. Try another one."));
            mtb_App_Show_Message(THIS_APP, problem.length() ? "NO MATCHES" : "NOTHING NOW", problem.length() ? "SEE THE WEB PAGE" : "TRY ANOTHER LEAGUE", ORANGE);
            mtb_App_Wait(THIS_APP, status == 200 ? FIXTURES_MINUTES * 60000UL : 60000);
            continue;
        }

        THIS_APP->mtb_App_Set_State("status", type == LIVE ? "Showing live matches." : type == FIXTURES ? "No live matches. Showing the next ones." : "Showing the table.");
        drawBackground(type);
        uint32_t start = millis(), minutes = type == LIVE ? LIVE_MINUTES : type == FIXTURES ? FIXTURES_MINUTES : STANDINGS_MINUTES;
        while(millis() - start < minutes * 60000UL && (type == LIVE ? showLiveMatches(THIS_APP, doc, more) : type == FIXTURES ? showFixtures(THIS_APP, doc, more) : showStandings(THIS_APP, doc)))
            if(!mtb_App_Wait(THIS_APP, 10)) break;              // A break even if the answer has nothing that can be shown
        more.mtb_Scroll_Active(STOP_SCROLL);
    }

    mtb_Delete_This_App(THIS_APP);
}
