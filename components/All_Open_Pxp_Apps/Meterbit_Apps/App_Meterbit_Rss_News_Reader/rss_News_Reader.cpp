#include <Arduino.h>
#include <HTTPClient.h>
#include <vector>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "tinyxml2.h"
#include "rssNews_ui.h"

#define HEADLINES_PER_FEED 8
#define MAX_FEED_BYTES 100000       // A larger feed would take too much memory

// To add a feed: a line here, and a switch with the same id in rssNews_ui.h
struct Feed_t { const char* id; const char* name; const char* url; };
static const Feed_t feeds[] = {
    {"bbc", "BBC News", "https://feeds.bbci.co.uk/news/rss.xml"},
    {"npr", "NPR", "https://feeds.npr.org/1001/rss.xml"},
    {"aljazeera", "Al Jazeera", "https://www.aljazeera.com/xml/rss/all.xml"},
    {"sky", "Sky News", "https://feeds.skynews.com/feeds/rss/world.xml"}
};
static const int FEEDS = sizeof(feeds) / sizeof(feeds[0]);

struct RssNews_Settings_t {
    bool on[8];                     // In the order of the list above
    char ownFeed[200];
    uint16_t minutes;
};

EXT_RAM_BSS_ATTR static RssNews_Settings_t settings;

EXT_RAM_BSS_ATTR TaskHandle_t rssNewsApp_Task_H = NULL;
void rssNewsApp_Task(void *dApplication);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *rssNewsApp;
Mtb_Applications* rssNewsApp_GetInstance() {
    if (!rssNewsApp) rssNewsApp = new Mtb_Applications_StatusBar(rssNewsApp_Task, &rssNewsApp_Task_H, "RSS News", {1,1}, 6144);
    return rssNewsApp;
}
MTB_REGISTER_APP_WITH_UI(rssNewsApp, 1, 1, manifest, ui_api, nullptr)

//****************************************************************************************
static void showSettingsOnPage() {
    for(int i = 0; i < FEEDS; i++) rssNewsApp->mtb_App_Set_State(feeds[i].id, settings.on[i]);
    rssNewsApp->mtb_App_Set_State("ownFeed", String(settings.ownFeed));
    rssNewsApp->mtb_App_Set_State("minutes", settings.minutes);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("rssNewsSet", &settings, sizeof(settings));
    showSettingsOnPage();
    rssNewsApp->elementRefresh = true;
}

static void setFeed(JsonDocument& command) {                    // app_command 0, with one feed's id, for example {"bbc": true}
    for(int i = 0; i < FEEDS; i++) if(command[feeds[i].id].is<bool>()) settings.on[i] = command[feeds[i].id];
    settingsChanged();
}

static void setOwnFeed(JsonDocument& command) {                 // app_command 1
    String url = command["url"] | "";
    url.trim();
    if(url.length() && !url.startsWith("http://") && !url.startsWith("https://")){
        rssNewsApp->mtb_App_Set_State("status", "The feed's address must start with http:// or https://");
        return;
    }
    strlcpy(settings.ownFeed, url.c_str(), sizeof(settings.ownFeed));
    settingsChanged();
}

static void setMinutes(JsonDocument& command) {                 // app_command 2
    settings.minutes = constrain(command["minutes"] | 15, 5, 120);
    settingsChanged();
}

//****************************************************************************************
static bool fetchFeed(const char* url, std::vector<String>& headlines) {
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(8000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if(!http.begin(url)) return false;
    Mtb_Psram_Text xml(MAX_FEED_BYTES);
    int status = http.GET();
    if(status < 0) status = http.GET();                         // The connection may have dropped for a moment
    int size = http.getSize();
    bool read = status == 200 && size <= MAX_FEED_BYTES && http.writeToStream(&xml) > 0;
    http.end();
    if(!read) ESP_LOGW("RSS News", "Feed not read: status %d, size %d, received %u: %.*s", status, size, (unsigned)xml.length, (int)strcspn(url, "?"), url);

    tinyxml2::XMLDocument doc;
    if(!read || doc.Parse(xml.text, xml.length) != tinyxml2::XML_SUCCESS) return false;
    tinyxml2::XMLElement* channel = doc.FirstChildElement("rss");
    if(channel) channel = channel->FirstChildElement("channel");
    if(!channel) return false;
    int count = 0;
    for(auto item = channel->FirstChildElement("item"); item && count < HEADLINES_PER_FEED; item = item->NextSiblingElement("item")){
        auto title = item->FirstChildElement("title");
        if(!title || !title->GetText()) continue;
        headlines.push_back(title->GetText());
        count++;
    }
    return count > 0;
}

void rssNewsApp_Task(void* dApplication) {
    Mtb_Applications *THIS_APP = (Mtb_Applications *) dApplication;

    settings = {};
    settings.on[0] = true;
    settings.minutes = 15;
    mtb_Read_Nvs_Struct("rssNewsSet", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setFeed, setOwnFeed, setMinutes);
    THIS_APP->mtb_App_Init();

    std::vector<String> headlines;
    while (THIS_APP_IS_ACTIVE == pdTRUE) {
        THIS_APP->elementRefresh = false;
        mtb_App_Show_Message(THIS_APP, "GETTING THE NEWS");
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        headlines.clear();
        String failed;
        int asked = 0;
        for(int i = 0; i <= FEEDS && THIS_APP_IS_ACTIVE == pdTRUE && !THIS_APP->elementRefresh; i++){
            bool own = i == FEEDS;
            if(own ? !settings.ownFeed[0] : !settings.on[i]) continue;
            asked++;
            if(!fetchFeed(own ? settings.ownFeed : feeds[i].url, headlines)) failed += (failed.length() ? ", " : "") + String(own ? "your own feed" : feeds[i].name);
        }
        if(THIS_APP->elementRefresh) continue;

        String status = asked ? "Showing " + String(headlines.size()) + " headlines." : String("Turn on a feed below.");
        if(failed.length()) status += " No headlines from: " + failed + ".";
        THIS_APP->mtb_App_Set_State("status", status);

        if(!headlines.empty()) mtb_App_Show_Headlines(THIS_APP, headlines, settings.minutes * 60000UL);
        else {
            mtb_App_Show_Message(THIS_APP, asked ? "NO ANSWER YET" : "NO FEED CHOSEN", asked ? "" : "SEE THE WEB PAGE", ORANGE);
            mtb_App_Wait(THIS_APP, asked ? 60000 : MTB_WAIT_FOR_CHANGE);
        }
    }
    mtb_Delete_This_App(THIS_APP);
}
