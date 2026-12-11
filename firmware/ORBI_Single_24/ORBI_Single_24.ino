#include <Preferences.h>
// ORBI | XIAO ESP32C3 | SH1106 + digital touch
#include <Arduino.h>
#include <initializer_list>
#include <stdint.h>
#include <time.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_wifi_default.h>
#include <freertos/event_groups.h>
#include <esp_netif.h>
#include <esp_event.h>
// The weather API returns bounded numeric fields and plain ASCII keys.
#define ARDUINOJSON_USE_DOUBLE 0
#define ARDUINOJSON_USE_LONG_LONG 0
#define ARDUINOJSON_DECODE_UNICODE 0
#include <ArduinoJson.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <Wire.h>
#include <Adafruit_SH110X.h>


// Use a 2.4 GHz network. Empty credentials enable offline face mode.
constexpr char WIFI_NAME[] = "";
constexpr char WIFI_PASS[] = "";
constexpr int SDA_PIN = 6, SCL_PIN = 7, TOUCH_PIN = 4;
constexpr bool TOUCH_ACTIVE_HIGH = true;
enum Gesture { None, Tap, DoubleTap, TripleTap, Hold };
struct Touch {
  bool raw = false, down = false, held = false;
  uint8_t taps = 0;
  uint32_t changed = 0, pressed = 0, released = 0;
  Gesture poll(bool level, uint32_t now) {
    if (level != raw) { raw = level; changed = now; }
    if (raw != down && now - changed >= 25) {
      down = raw;
      if (down) { pressed = now; held = false; }
      else if (!held) {
        released = now;
        if (++taps == 3) { taps=0; return TripleTap; }
      }
    }
    if (down && !held && now - pressed >= 750) {
      held = true; taps = 0; return Hold;
    }
    if (taps && !raw && !down && now - released >= 280) {
      Gesture result = taps==2 ? DoubleTap : Tap;
      taps=0; return result;
    }
    return None;
  }
};
struct Day { char date[11]; int high, low, code; };
struct Weather {
  bool valid;
  int temp, feels, humidity, code;
  Day days[3];
  uint32_t received;
};
void startNetwork();
bool takeWeather(Weather &out);
const char* sky(int code);

// UTC transition instants under the current UK and US daylight-saving rules.
inline int sundayOffset(const tm &utc);
inline int sundayOffset(const tm &utc) {
  int firstWeekday = (utc.tm_wday - (utc.tm_mday-1)%7 + 7)%7;
  return 1 + (7-firstWeekday)%7;
}
inline bool afterSunday(const tm &u,int day,int hour);
inline bool afterSunday(const tm &u,int day,int hour) {
  return u.tm_mday>day || (u.tm_mday==day && u.tm_hour>=hour);
}
inline int offsetHours(const tm &u,bool london);
inline int offsetHours(const tm &u,bool london) {
  int month=u.tm_mon+1, first=sundayOffset(u);
  if (london) {
    int last=first+7*((31-first)/7);
    bool summer=(month>3 && month<10) || (month==3 && afterSunday(u,last,1)) ||
                (month==10 && !afterSunday(u,last,1));
    return summer ? 1 : 0;
  }
  bool summer=(month>3 && month<11) || (month==3 && afterSunday(u,first+7,7)) ||
              (month==11 && !afterSunday(u,first,6));
  return summer ? -4 : -5;
}

// ESP-NOW station packet v1. int32 fields are little-endian on both ESP32s.
struct RoomPacket { uint32_t tag; int32_t temp100, rh100, lux; };
static_assert(sizeof(RoomPacket) == 16);
struct RoomReading { RoomPacket packet; uint32_t receivedAt; };
static QueueHandle_t roomQueue;
static bool showRoom = false;

static void receiveRoom(const esp_now_recv_info_t*, const uint8_t* data, int size);
static void receiveRoom(const esp_now_recv_info_t*, const uint8_t* data, int size) {
  RoomReading reading{};
  if (size != sizeof(RoomPacket)) return;
  memcpy(&reading.packet, data, sizeof(RoomPacket));
  if (reading.packet.tag != 0x44423032) return;
  reading.receivedAt = millis();
  xQueueOverwrite(roomQueue, &reading);
}
static QueueHandle_t updates;
static EventGroupHandle_t wifiEvents;
static bool wifiOnline();
static bool wifiOnline() {
  return wifiEvents && (xEventGroupGetBits(wifiEvents) & BIT0);
}
static void onOrbiNetwork(void*,esp_event_base_t base,int32_t id,void*);
static void onOrbiNetwork(void*,esp_event_base_t base,int32_t id,void*) {
  if (base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) xEventGroupSetBits(wifiEvents,BIT0);
  else if (base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED)
    xEventGroupClearBits(wifiEvents,BIT0);
}
// Station-only Wi-Fi uses the ESP32 core's native driver.
static bool beginStation();
static bool beginStation() {
  esp_err_t err=esp_netif_init();
  if (err!=ESP_OK && err!=ESP_ERR_INVALID_STATE) return false;
  err=esp_event_loop_create_default();
  if (err!=ESP_OK && err!=ESP_ERR_INVALID_STATE) return false;
  if (!esp_netif_get_handle_from_ifkey("WIFI_STA_DEF") && !esp_netif_create_default_wifi_sta()) return false;
  wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&init)!=ESP_OK) return false;
  if (esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,onOrbiNetwork,nullptr)!=ESP_OK ||
      esp_event_handler_register(WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,onOrbiNetwork,nullptr)!=ESP_OK)
    return false;
  wifi_config_t cfg={};
  size_t ssidLen=strlen(WIFI_NAME),passLen=strlen(WIFI_PASS);
  if (ssidLen>sizeof(cfg.sta.ssid) || passLen>sizeof(cfg.sta.password)) return false;
  memcpy(cfg.sta.ssid,WIFI_NAME,ssidLen); memcpy(cfg.sta.password,WIFI_PASS,passLen);
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK ||
      esp_wifi_set_config(WIFI_IF_STA,&cfg)!=ESP_OK || esp_wifi_start()!=ESP_OK) return false;
  if (roomQueue && (esp_now_init()!=ESP_OK || esp_now_register_recv_cb(receiveRoom)!=ESP_OK))
    Serial.println("Room receiver setup failed");
  if (WIFI_NAME[0]) esp_wifi_connect();
  else esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  return true;
}
static const char url[] =
  "https://api.open-meteo.com/v1/forecast?latitude=28.6139&longitude=77.2090"
  "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code"
  "&daily=weather_code,temperature_2m_max,temperature_2m_min"
  "&timezone=Asia%2FKolkata&forecast_days=4";

const char* sky(int c);
const char* sky(int c) {
  if (c <= 1) return "Clear";
  if (c <= 3) return "Cloudy";
  if (c <= 48) return "Fog";
  if (c <= 57) return "Drizzle";
  if (c <= 67 || (c >= 80 && c <= 82)) return "Rain";
  if (c <= 86) return "Snow";
  return "Storm";
}
struct Body { char bytes[4096]; size_t length; bool overflow; };
static esp_err_t collect(esp_http_client_event_t *event);
static esp_err_t collect(esp_http_client_event_t *event) {
  if (event->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
  Body &body = *static_cast<Body*>(event->user_data);
  if (event->data_len > sizeof(body.bytes) - body.length) {
    body.overflow = true;
    return ESP_FAIL;
  }
  memcpy(body.bytes + body.length, event->data, event->data_len);
  body.length += event->data_len;
  return ESP_OK;
}
static bool fetch(Weather &w);
static bool fetch(Weather &w) {
  static Body body;
  body.length = 0; body.overflow = false;
  esp_http_client_config_t cfg = {};
  cfg.url = url; cfg.timeout_ms = 6000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.event_handler = collect; cfg.user_data = &body;
  esp_http_client_handle_t client = esp_http_client_init(&cfg);
  if (!client) return false;
  esp_err_t result = esp_http_client_perform(client);
  int status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  if (result != ESP_OK || status != 200 || body.overflow) {
    Serial.printf("Weather: HTTP %d, %s\n", status, esp_err_to_name(result));
    return false;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body.bytes, body.length)) return false;
  JsonObjectConst c = doc["current"];
  if (!c["temperature_2m"].is<float>() || !c["apparent_temperature"].is<float>() ||
      !c["relative_humidity_2m"].is<int>() || !c["weather_code"].is<int>()) return false;
  w.temp = lroundf(c["temperature_2m"].as<float>());
  w.feels = lroundf(c["apparent_temperature"].as<float>());
  w.humidity = c["relative_humidity_2m"]; w.code = c["weather_code"];
  JsonObjectConst daily = doc["daily"];
  for (int i = 1; i <= 3; ++i) {
    const char *date = daily["time"][i];
    if (!date || strlen(date) != 10 || !daily["temperature_2m_max"][i].is<float>() ||
        !daily["temperature_2m_min"][i].is<float>() || !daily["weather_code"][i].is<int>()) return false;
    Day &d = w.days[i-1]; strlcpy(d.date, date, sizeof(d.date));
    d.high = lroundf(daily["temperature_2m_max"][i].as<float>());
    d.low = lroundf(daily["temperature_2m_min"][i].as<float>());
    d.code = daily["weather_code"][i];
  }
  w.received = millis(); w.valid = true;
  return true;
}
static void network(void*);
static void network(void*) {
  if (!beginStation()) {
    Serial.println("Wi-Fi setup failed"); vTaskDelete(nullptr); return;
  }
  if (!WIFI_NAME[0]) { vTaskDelete(nullptr); return; }
  configTzTime("IST-5:30", "pool.ntp.org", "time.google.com");
  uint32_t lastTry = 0, interval = 0, lastJoin = millis();
  for (;;) {
    uint32_t now = millis();
    if (!wifiOnline()) {
      if (now-lastJoin >= 30000) { esp_wifi_connect(); lastJoin = now; }
      interval = 0;
    } else if (time(nullptr) > 1700000000 && now-lastTry >= interval) {
      Weather w{};
      bool ok = fetch(w);
      if (ok) xQueueOverwrite(updates, &w);
      lastTry = millis(); interval = ok ? 600000 : 60000;
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
void startNetwork();
void startNetwork() {
  roomQueue=xQueueCreate(1,sizeof(RoomReading));
  wifiEvents=xEventGroupCreate();
  if (!wifiEvents) return;
  updates = xQueueCreate(1, sizeof(Weather));
  if (!updates || xTaskCreate(network,"weather",8192,nullptr,1,nullptr) != pdPASS)
    Serial.println("Network worker unavailable");
}
bool takeWeather(Weather &out);
bool takeWeather(Weather &out) { return updates && xQueueReceive(updates,&out,0) == pdTRUE; }

static Adafruit_SH1106G oled(128,64,&Wire,-1,400000,400000);
constexpr uint16_t W = SH110X_WHITE, B = SH110X_BLACK;
enum Mood { Normal, Happy, Wow, Sleepy, Angry, Sad, Excited, Love, Curious, Shy, Wink, Starry, Cool, Laughing, Nervous, MoodCount };
static Touch touch;
static Weather weather{};
static int page = 0, selected = -1;
static bool showDetailPage = false, displayReady = false;
static uint32_t painted, blinkAt, moodAt;
static bool showMood = false;
static float gazeX=0, gazeY=0;
static float gazeVX=0,gazeVY=0;
static int shownMood=Happy, wantedMood=Happy;
static uint32_t moodTransitionAt=0;
static int laptopStats[5]={-1,-1,-1,-1,-1}; // CPU, RAM, GPU, battery, charging
static uint32_t laptopStatsAt=0;
static bool laptopStatsValid=false;
static const char *names[] = {"Neutral","Happy","Surprised","Sleepy","Angry","Sad","Excited","Love","Curious",
  "Shy","Winking","Starstruck","Cool","Laughing","Nervous"};
static_assert(sizeof(names)/sizeof(names[0]) == MoodCount, "Missing face label");
static bool heartBurst = false;
static uint32_t heartStarted = 0;

// The countdown keeps running while another page is visible.
struct FocusTimer {
  enum Phase { Ready, Running, Paused, Finished };
  Phase phase = Ready;
  unsigned minutes = 25;
  uint32_t remaining = 25u*60000, resumed = 0;
  uint32_t left(uint32_t now) const {
    if (phase != Running) return remaining;
    uint32_t elapsed = now-resumed;
    return elapsed >= remaining ? 0 : remaining-elapsed;
  }
  void toggle(uint32_t now) {
    if (phase == Running) {
      remaining = left(now);
      phase = remaining ? Paused : Finished;
    } else {
      if (phase == Finished) remaining = minutes*60000u;
      resumed = now;
      phase = Running;
    }
  }
  void presetOrReset() {
    if (phase == Running) return;
    if (phase == Ready) minutes = minutes==25 ? 5 : minutes==5 ? 15 : 25;
    remaining = minutes*60000u;
    phase = Ready;
  }
  bool finishedNow(uint32_t now) {
    if (phase != Running || left(now)) return false;
    remaining = 0;
    phase = Finished;
    return true;
  }
};
static FocusTimer focusTimer;
static bool focusNotice = false;
static uint32_t noticeAt = 0;

static bool device(uint8_t addr);
static bool device(uint8_t addr) {
  Wire.beginTransmission(addr); return Wire.endTransmission() == 0;
}
// USB messages contain only a mode number or one prewrapped 4 x 21 character page.
static int desktopMode=0, answerIndex=0, answerCount=0;
static uint32_t lastDesktop=0;
static bool hqSync=false, hqThinking=false;
static uint32_t hqLast=0, hqFrame=0;
static int hqPendingAck=0;
static uint8_t videoPixels[1024]={}, videoStage[1024]={};
static unsigned videoSequence=0, videoDrawAck=0;
static int videoChunkNext=0;
static uint32_t videoChunkAt=0;
static uint32_t idleDelay=0,idleSince=0,idleMediaAt=0,wakeAt=0;
static bool idleMedia=false;
static int wakeStyle=3,wakeChoice=0; // 0 uh-oh, 1 umm, 2 shy, 3 random
static int priorScreen=-1;
static void enterIdle(uint32_t now) {
  page=9; idleMedia=false; idleMediaAt=0; videoChunkNext=0;videoDrawAck=0;
  showDetailPage=false;showMood=false;heartBurst=false;idleSince=now;
}
static int hexDigit(char c) { return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1; }
static char answerRows[4][22]={};
static void desktopPacket(const char *line,uint32_t now);
static void desktopPacket(const char *line,uint32_t now) {
  if (!strcmp(line,"ORBI?")) { Serial.println("ORBI12 READY"); return; }
  if (!strcmp(line,"SYNC2")) { hqSync=true; hqLast=now; Serial.println("ORBI2 SYNC"); Serial.println("ORBI21 MEDIA"); Serial.println("ORBI22 STATS"); Serial.println("ORBI23 VIDEOACK"); Serial.println("ORBI24 IDLE"); return; }
  if (!strncmp(line,"IDLE ",5)) {
    int seconds,style;char extra;
    if(hqSync && sscanf(line+5,"%d %d %c",&seconds,&style,&extra)==2 &&
       (seconds==0 || (seconds>=5 && seconds<=3600)) && style>=0 && style<=3) {
      idleDelay=(uint32_t)seconds*1000;wakeStyle=style;idleSince=now;
      if(!idleDelay && page>=9) {page=0;videoDrawAck=0;videoChunkNext=0;}
    }
    return;
  }
  if (!strcmp(line,"IDLENOW")) { if(hqSync && idleDelay && page==0 && !hqThinking) enterIdle(now); return; }
  if (!strcmp(line,"IDLECLEAR")) { idleMedia=false;videoChunkNext=0;videoDrawAck=0;return; }
  if (!strcmp(line,"STATS")) { if(hqSync && page!=6 && page!=7) { page=8; hqThinking=false; showDetailPage=false; } return; }
  if (!strcmp(line,"STOFF")) { laptopStatsValid=false; if(page==8) page=0; return; }
  if (!strncmp(line,"T ",2)) {
    int a,b,c,d,e; char extra;
    if(hqSync && sscanf(line+2,"%d %d %d %d %d %c",&a,&b,&c,&d,&e,&extra)==5 &&
       a>=-1 && a<=100 && b>=-1 && b<=100 && c>=-1 && c<=100 && d>=-1 && d<=100 && e>=-1 && e<=1) {
      laptopStats[0]=a;laptopStats[1]=b;laptopStats[2]=c;laptopStats[3]=d;laptopStats[4]=e;
      laptopStatsAt=now;laptopStatsValid=true;
    }
    return;
  }
  if (!strncmp(line,"E ",2)) {
    int value; char extra;
    if(hqSync && sscanf(line+2,"%d %c",&value,&extra)==1 && value>=0 && value<MoodCount && page!=6 && page!=7) {
      selected=value;page=0;idleSince=now;showMood=true;moodAt=now;
    }
    return;
  }
  if (!strcmp(line,"VIDEO")) { if(hqSync) { memset(videoPixels,0,sizeof(videoPixels)); videoChunkNext=0; videoDrawAck=0; page=7; hqThinking=false; hqPendingAck=0; showDetailPage=false; Serial.println("VREADY"); } return; }
  if (!strcmp(line,"VIDSTOP")) { if(page==7) page=0; return; }
  // VC ssssss ii plus up to 96 bytes in hex. Stop-and-wait flow control.
  if (!strncmp(line,"VC ",3)) {
    if((page!=7 && page!=9) || !hqSync || strlen(line)<13 || line[9]!=' ' || line[12]!=' ') return;
    for(int i=3;i<9;i++) if(line[i]<'0'||line[i]>'9') return;
    for(int i=10;i<12;i++) if(line[i]<'0'||line[i]>'9') return;
    unsigned seq=0; for(int i=3;i<9;i++) seq=seq*10+line[i]-'0';
    int chunk=(line[10]-'0')*10+line[11]-'0';
    if(!seq || chunk>10) return;
    int offset=chunk*96, count=min(96,1024-offset);
    if(strlen(line)!=(size_t)(13+2*count)) return;
    for(int i=13;i<13+2*count;i++) if(hexDigit(line[i])<0) return;
    if(chunk==0) { videoSequence=seq; videoChunkNext=0; }
    if(seq!=videoSequence || chunk!=videoChunkNext) return;
    for(int i=0;i<count;i++) videoStage[offset+i]=(hexDigit(line[13+2*i])<<4)|hexDigit(line[14+2*i]);
    videoChunkAt=now; videoChunkNext++;
    if(chunk==10) { memcpy(videoPixels,videoStage,1024); videoDrawAck=seq; videoChunkNext=0; if(page==9) {idleMedia=true;idleMediaAt=now;} }
    Serial.printf("VCACK %06u %02d\n",seq,chunk);
    return;
  }
  if (line[0]=='V' && line[1]==' ' && strlen(line)==2050) {
    if(page!=7 || !hqSync) return;
    for(int i=2;i<2050;i++) if(hexDigit(line[i])<0) return;
    for(int i=0;i<1024;i++) videoPixels[i]=(hexDigit(line[2+2*i])<<4)|hexDigit(line[3+2*i]);
    return;
  }
  if (!strcmp(line,"AUTO")) { selected=-1; showMood=false; return; }
  if (!strcmp(line,"THINK")) { hqThinking=true; hqLast=now; page=0; showDetailPage=false; hqPendingAck=0; return; }
  if (!strcmp(line,"STOPTHINK")) { hqThinking=false; return; }
  if (!strcmp(line,"FACE")) { idleSince=now; page=0; showDetailPage=false; hqThinking=false; hqPendingAck=0; return; }
  if (line[0]=='M' && strlen(line)==2 && line[1]>='0' && line[1]<='5') {
    desktopMode=line[1]-'0'; lastDesktop=now; hqLast=now; return;
  }
  // Aiii/nnn plus 84 printable bytes, where iii starts at 001.
  if (strlen(line)!=92 || line[0]!='A' || line[4]!='/') return;
  for (int i=1;i<=7;i++) if(i!=4 && (line[i]<'0' || line[i]>'9')) return;
  int idx=100*(line[1]-'0')+10*(line[2]-'0')+line[3]-'0';
  int total=100*(line[5]-'0')+10*(line[6]-'0')+line[7]-'0';
  if (idx<1 || idx>total || total<1) return;
  for(int i=8;i<92;i++) if(line[i]<32 || line[i]>126) return;
  for(int row=0;row<4;row++) memcpy(answerRows[row],line+8+21*row,21);
  answerIndex=idx; answerCount=total; page=6; showDetailPage=false; hqThinking=false; hqPendingAck=idx;
}
static void pollDesktop(uint32_t now);
static void pollDesktop(uint32_t now) {
  static char line[2052]; static size_t used=0; static bool discard=false;
  for(int budget=512;budget>0 && Serial.available();--budget) {
    int ch=Serial.read();
    if(ch=='\r' || ch<0) continue;
    if(ch=='\n') {
      if(!discard) {line[used]=0; desktopPacket(line,now);}
      used=0; discard=false;
    } else if(used<sizeof(line)-1 && !discard) line[used++]=ch;
    else discard=true;
  }
}

static int mood();
static int mood() {
  if (selected >= 0) return selected;
  if (!weather.valid) return Happy;
  if (weather.code >= 95) return Wow;
  if (weather.code >= 51) return Sad;
  if (weather.temp > 35) return Angry;
  if (weather.temp < 10) return Sleepy;
  return weather.code <= 1 ? Happy : Normal;
}
static bool eastClocks = false;
static void header(const char *text);
static void center(int y,const char *s);
static void label(int x,int y,const char *s);
// Moon Courier. Fixed-step physics; coordinates are pixels in the 128x64 viewport.
struct MoonRun {
  enum Phase { Title, Playing, Over } phase=Title;
  enum { FLOOR_Y=53, HERO_X=22 };
  struct Rock { float x; uint8_t kind; };
  Rock rock[2];
  float lift=0, up=0, distance=0;
  unsigned score=0, best=0, passed=0;
  uint32_t frameAt=0, lostAt=0;
  int buffered=0;
  static int width(int kind) { return kind==0?7:kind==1?13:16; }
  static int height(int kind) { return kind==0?10:kind==1?7:3; }
  float speed() const { return 53.f+min(40.f,distance*.013f); }
  float gap() const { return speed()*.82f+random(12,29); }
  void begin(uint32_t now) {
    phase=Playing; lift=up=distance=0; buffered=0; score=passed=0;
    rock[0]={115,0}; rock[1]={115+width(0)+gap(),(uint8_t)random(3)};
    frameAt=now;
  }
  void advance(bool down) {
    const float dt=.016f, dx=speed()*dt;
    if (buffered>0) {
      if (lift==0) { up=112; buffered=0; }
      else buffered-=16;
    }
    if (!down && up>82) up=82;
    lift+=up*dt; up-=310*dt;
    if (lift<=0) { lift=0; up=0; }
    distance+=dx;
    for (Rock &r : rock) {
      float oldRight=r.x+width(r.kind);
      r.x-=dx;
      // Small inset forgives grazing a horn or a single edge pixel.
      if (r.x+1<HERO_X+10 && r.x+width(r.kind)-1>HERO_X+2 &&
          lift+1<height(r.kind)) { phase=Over; return; }
      if (oldRight>=HERO_X && r.x+width(r.kind)<HERO_X) passed++;
    }
    for (int i=0;i<2;i++) {
      Rock &r=rock[i];
      if (r.x+width(r.kind)<0) {
        Rock &other=rock[1-i];
        r.x=other.x+width(other.kind)+gap(); r.kind=random(3);
      }
    }
    score=(unsigned)(distance/8)+passed*5;
  }
  bool tick(uint32_t now,bool down) {
    if (phase!=Playing) return false;
    // Limit catch-up after a display stall.
    if (now-frameAt>80) frameAt=now-80;
    while (now-frameAt>=16) {
      frameAt+=16; advance(down);
      if (phase==Over) { lostAt=now; return true; }
    }
    return false;
  }
};
static MoonRun moon;
static Preferences gamePrefs;
static bool prefsReady=false;
static void stepMoon(uint32_t now,bool pressed);
static void stepMoon(uint32_t now,bool pressed) {
  if (pressed) {
    if (moon.phase==MoonRun::Title ||
        (moon.phase==MoonRun::Over && now-moon.lostAt>350)) moon.begin(now);
    if (moon.phase==MoonRun::Playing) moon.buffered=112;
  }
  if (moon.tick(now,touch.down) && moon.score>moon.best) {
    moon.best=moon.score;
    if (prefsReady) gamePrefs.putUInt("best",moon.best);
  }
}
static void drawMoon(uint32_t now);
static void drawMoon(uint32_t now) {
  char text[32];
  if (moon.phase==MoonRun::Title) {
    header("MOON COURIER"); center(19,"Touch to launch");
    center(32,"Hold for higher jump"); center(47,"Long hold: exit"); return;
  }
  if (moon.phase==MoonRun::Over) {
    header("RUN COMPLETE");
    snprintf(text,sizeof(text),"Score %u   Best %u",moon.score,moon.best);
    center(23,text); center(40,"Tap to retry"); center(54,"Hold to exit"); return;
  }
  snprintf(text,sizeof(text),"%u",moon.score); label(2,1,text);
  oled.drawCircle(113,13,6,W); oled.fillCircle(116,11,5,B);
  for (int i=0;i<11;i++) {
    int x=(i*37+128-((int)(moon.distance*.2f)%128))%128;
    oled.drawPixel(x,12+(i*17)%23,W);
  }
  // A distant ridgeline moves more slowly than the foreground.
  int ridge=(int)(moon.distance*.23f)%39;
  for (int i=-1;i<5;i++) {
    int x=i*39-ridge;
    oled.drawLine(x,44,x+16,34,W); oled.drawLine(x+16,34,x+27,41,W);
    oled.drawLine(x+27,41,x+32,38,W); oled.drawLine(x+32,38,x+39,44,W);
    oled.drawLine(x+15,36,x+17,37,W);
  }
  oled.drawFastHLine(0,MoonRun::FLOOR_Y+1,128,W);
  for (int i=0;i<5;i++) {
    int x=(i*31+128-((int)moon.distance%128))%128;
    oled.drawFastHLine(x,58+i%3,4,W);
  }
  for (const auto &r:moon.rock) {
    int x=(int)r.x,y=MoonRun::FLOOR_Y;
    if (r.kind==0) {
      oled.fillTriangle(x,y-4,x+3,y-10,x+6,y-4,W); oled.fillRect(x+1,y-4,5,5,W);
    } else if (r.kind==1) {
      oled.drawRoundRect(x,y-6,13,7,2,W); oled.drawFastVLine(x+3,y-5,4,W);
    } else {
      oled.fillRoundRect(x,y-2,16,3,1,W); oled.drawPixel(x+11,y-1,B);
    }
  }
  int x=MoonRun::HERO_X, y=MoonRun::FLOOR_Y-(int)moon.lift;
  int stride=moon.lift>0?1:(now/90)%3;
  oled.drawFastHLine(x+2,55,max(3,10-(int)moon.lift/3),W);
  // Dark outline keeps the crest and backpack legible against distant hills.
  oled.fillRoundRect(x-3,y-12,18,12,5,B);
  oled.fillTriangle(x-8,y-10,x+2,y-6,x+3,y-2,W);
  oled.fillRoundRect(x-1,y-10,13,9,4,W);
  oled.fillRoundRect(x+5,y-17,9,10,2,W);
  oled.fillRect(x+10,y-12,7,4,W);
  oled.drawFastHLine(x+13,y-9,4,B); oled.drawPixel(x+11,y-15,B);
  for(int i=0;i<3;i++) oled.fillTriangle(x+i*3,y-9-i*2,x+i*3+3,y-9-i*2,x+i*3-1,y-13-i*2,W);
  oled.fillRect(x,y-9,6,6,B); oled.drawRect(x,y-9,6,6,W);
  oled.drawFastHLine(x+2,y-7,2,W);
  oled.drawLine(x+3,y-3,x+2-stride,y,W); oled.drawFastHLine(x+1-stride,y,3,W);
  oled.drawLine(x+8,y-3,x+6+stride,y-1,W);
  if (moon.lift<1 && stride) {
    oled.drawPixel(x-6,y-1,W); oled.drawPixel(x-8-stride,y-3,W);
  }
}

// Lantern Glider: fly a paper bird through pairs of floating lanterns.
struct GliderRun {
  enum Phase { Title, Playing, Over } phase=Title;
  float y=31, velocity=0, gateX=116;
  int gateY=30;
  unsigned score=0,best=0;
  bool counted=false;
  uint32_t frameAt=0, lostAt=0;
  int gap() const { return 30-min(8,(int)(score/3)); }
  void begin(uint32_t now) {
    y=31; velocity=-52; gateX=116; gateY=32; score=0; counted=false;
    frameAt=now; phase=Playing;
  }
  void step() {
    y+=velocity*.016f; velocity=min(85.f,velocity+158*.016f);
    gateX-=(40.f+min(22.f,score*0.85f))*.016f;
    float half=gap()*.5f;
    if (y<4 || y>59 || (gateX<33 && gateX+9>26 &&
        (y-2<gateY-half || y+2>gateY+half))) { phase=Over; return; }
    if (!counted && gateX+9<=26) { counted=true; score++; }
    if (gateX < -12) {
      gateX=130; gateY=constrain(gateY+(int)random(-11,12),20,43); counted=false;
    }
  }
  bool tick(uint32_t now) {
    if (phase!=Playing) return false;
    if (now-frameAt>80) frameAt=now-80;
    while(now-frameAt>=16) {
      frameAt+=16; step();
      if (phase==Over) { lostAt=now; return true; }
    }
    return false;
  }
};
static GliderRun glider;
static void stepGlider(uint32_t now,bool press);
static void stepGlider(uint32_t now,bool press) {
  if (press) {
    if (glider.phase==GliderRun::Title ||
        (glider.phase==GliderRun::Over && now-glider.lostAt>350)) glider.begin(now);
    else if (glider.phase==GliderRun::Playing) glider.velocity=-52;
  }
  if (glider.tick(now) && glider.score>glider.best) {
    glider.best=glider.score;
    if (prefsReady) gamePrefs.putUInt("gliderBest",glider.best);
  }
}
static void drawGlider(uint32_t now);
static void drawGlider(uint32_t now) {
  char text[32];
  if (glider.phase!=GliderRun::Playing) {
    header(glider.phase==GliderRun::Title?"LANTERN GLIDER":"FLIGHT OVER");
    snprintf(text,sizeof(text),"Score %u   Best %u",glider.score,glider.best);
    center(21,glider.phase==GliderRun::Title?"Fly between lanterns":text);
    center(37,glider.phase==GliderRun::Title?"Tap to fly":"Tap to retry");
    center(52,"Hold for Face"); return;
  }
  for(int i=0;i<9;i++) {
    int x=(128+i*31-(int)((now/110)%128))%128;
    oled.drawPixel(x,11+(i*19)%44,W);
  }
  int x=(int)glider.gateX,half=glider.gap()/2;
  for(int side=-1;side<=1;side+=2) {
    int end=glider.gateY+side*half, top=side<0?end-10:end;
    oled.drawLine(x+4,side<0?0:63,x+4,side<0?top:top+10,W);
    oled.fillRoundRect(x,top,10,11,3,W);
    oled.drawFastVLine(x+3,top+2,7,B); oled.drawFastVLine(x+6,top+2,7,B);
    oled.drawFastHLine(x+1,end,8,W);
  }
  int y=(int)glider.y;
  oled.fillTriangle(22,y-2,36,y,27,y+4,W);
  int wing=glider.velocity<0?-7:5;
  oled.fillTriangle(25,y,22,y+wing,31,y,W);
  oled.drawLine(25,y,30,y+1,B);
  snprintf(text,sizeof(text),"%u",glider.score); label(2,1,text);
}

static void control(Gesture g,uint32_t now);
static void control(Gesture g,uint32_t now) {
  if(page>=9) return;
  if(page==7 || page==8) { if(g==Hold || (page==8 && g==Tap)) page=0; return; }
  if(page==6) {
    if(g==Hold) { page=0; hqPendingAck=0; }
    else if(g==TripleTap && answerIndex>1) Serial.println("PAGE 1");
    else if(g==Tap && answerIndex<answerCount) Serial.printf("PAGE %d\n",answerIndex+1);
    else if(g==DoubleTap && answerIndex>1) Serial.printf("PAGE %d\n",answerIndex-1);
    return;
  }
  if (page==5) {
    if (g==Hold) { page=0; moon.phase=MoonRun::Title; }
    return;
  }
  if (page==0 && g==TripleTap) { page=5; moon.phase=MoonRun::Title; return; }
  if (page==4) {
    if (g==Hold) { page=0; glider.phase=GliderRun::Title; }
    return;
  }
  if (g == Tap) {
    if (page == 2 && showRoom) { showRoom = false; return; }
    if (showDetailPage) showDetailPage = false;
    else page = (page+1)%5;
    showMood = false;
  } else if (g == Hold) {
    if (page == 2) showRoom = false;
    if (page == 0) {
      selected = (selected+1) % (MoodCount+1);
      if (selected == MoodCount) selected = -1;
      showMood = true; moodAt = now;
    } else if (page == 3) focusTimer.toggle(now);
    else showDetailPage = !showDetailPage;
  } else if (g == DoubleTap) {
    if (page == 0) {
      heartBurst = true;
      heartStarted = now;
    } else if (page == 2) { showRoom = !showRoom; showDetailPage = false; }
    else if (page == 3) focusTimer.presetOrReset();
    else if (page == 1) {
      if (showDetailPage) eastClocks=!eastClocks;
      showDetailPage=true;
    }
  }
}
static void label(int x,int y,const char *s);
static void label(int x,int y,const char *s) { oled.setCursor(x,y); oled.print(s); }
static void center(int y,const char *s);
static void center(int y,const char *s) {
  int16_t x0,y0; uint16_t w,h;
  oled.getTextBounds(s,0,y,&x0,&y0,&w,&h);
  label((128-(int)w)/2-x0,y,s);
}
static void heart(int x,int y);
static void heart(int x,int y) {
  oled.fillCircle(x-2,y,2,W); oled.fillCircle(x+2,y,2,W);
  oled.fillTriangle(x-4,y+1,x+4,y+1,x,y+6,W);
}
static void eye(int cx,int cy,int m,float open,bool left,uint32_t now);
static void eye(int cx,int cy,int m,float open,bool left,uint32_t now) {
  if (m == Cool) {
    oled.fillRoundRect(cx-17,cy-8,34,18,5,W);
    oled.drawLine(cx-9,cy+4,cx-2,cy-4,B);
    oled.drawFastHLine(left?cx+16:cx-25,cy-4,10,W);
    return;
  }
  if (m == Starry) {
    int h = max(1,(int)(13*open));
    oled.fillTriangle(cx-12,cy-3,cx+12,cy-3,cx,cy+h,W);
    oled.fillTriangle(cx,cy-h,cx-8,cy+h/2,cx+8,cy+h/2,W);
    return;
  }
  if (m == Laughing || (m == Wink && left)) {
    for (int dy=0;dy<3;dy++) {
      oled.drawLine(cx-12,cy+3+dy,cx,cy-4+dy,W);
      oled.drawLine(cx,cy-4+dy,cx+12,cy+3+dy,W);
    }
    return;
  }
  int width = m==Wow ? 29 : 34;
  int height = m==Sleepy ? 13 : (m==Curious && !left ? 20 : 29);
  int h = max(2,(int)roundf(height*open));
  int x=cx-width/2,y=cy-h/2;
  oled.fillRoundRect(x,y,width,h,min(8,h/2),W);
  if (h < 8) return;
  int r=min(m==Wow ? 4 : 6,(h-2)/2);
  int px=cx+(int)gazeX, py=cy+constrain((int)gazeY,-(h/2-r),h/2-r);
  if (m == Shy) { px=cx+(left?4:-4); py=cy+min(3,h/2-r); }
  if (m == Nervous) px=cx+(int)(6*sinf(now*0.013f));
  oled.fillCircle(px,py,r,B);
  if (r>=4) oled.fillCircle(px+2,py-2,1,W);
  if (m==Angry || m==Sad) {
    bool innerLow = (m==Angry)==left;
    oled.fillTriangle(x,y,x+width,y,innerLow?x+width:x,y+8,B);
  }
  if (m==Happy || m==Excited) oled.fillCircle(cx,cy+h/2+13,15,B);
}
static void face(uint32_t now);
static void face(uint32_t now) {
  // Manual moods and the pet gesture take priority over the desktop overlay.
  int activity=(!heartBurst && selected<0 && now-lastDesktop<5500)?desktopMode:0;
  const int workMoods[]={Normal,Happy,Curious,Normal,Shy,Excited};
  if(hqThinking && now-hqLast<5500) activity=2;
  int requested=(hqThinking && now-hqLast<5500)?Curious:(heartBurst ? Love : (activity?workMoods[activity]:mood()));
  if(requested!=wantedMood) { wantedMood=requested; moodTransitionAt=now; }
  uint32_t transitionAge=now-moodTransitionAt;
  float morph=1.f;
  if(transitionAge<260) {
    if(transitionAge>=130) shownMood=wantedMood;
    float p=transitionAge/260.f;
    morph=0.22f+0.78f*fabsf(2.f*p-1.f);
  } else shownMood=wantedMood;
  int m=shownMood;
  // Choose small glances and ease into them on each face frame.
  static uint32_t lastGlance=0, interval=1600;
  static int targetX=0, targetY=0;
  if (now-lastGlance>=interval) {
    targetX=random(-6,7); targetY=random(-3,4);
    lastGlance=now; interval=random(1200,3300);
  }
  // Damped spring gaze; bounded so pupils stay within the normal eye geometry.
  gazeVX=(gazeVX+(targetX-gazeX)*0.18f)*0.66f;
  gazeVY=(gazeVY+(targetY-gazeY)*0.18f)*0.66f;
  gazeX=constrain(gazeX+gazeVX,-7.f,7.f);
  gazeY=constrain(gazeY+gazeVY,-4.f,4.f);
  if ((int32_t)(now-blinkAt)>180) blinkAt=now+(m==Sleepy?random(1000,2300):random(2000,4800));
  int elapsed=(int32_t)(now-blinkAt);
  float open=(elapsed>=0 && elapsed<=180 ? fabsf(elapsed-90)/90.f : 1.f)*morph;
  int bob=roundf(sinf(now*0.003f)*(m==Excited?2.f:1.f));
  int cy=28+bob+(int)(gazeY*0.4f);
  eye(39+(int)(gazeX*0.4f),cy,m,open,true,now);
  eye(89+(int)(gazeX*0.4f),cy,m,open,false,now);
  int my=52+bob;
  if (m==Love) { heart(64,my-1); heart(110,6); }
  else if (m==Laughing) {
    oled.fillCircle(64,my-2,6,W); oled.fillRect(57,my-9,15,6,B);
  } else if (m==Shy) {
    for (int i=0;i<3;i++) {
      oled.drawLine(20+4*i,43,23+4*i,40,W);
      oled.drawLine(96+4*i,43,99+4*i,40,W);
    }
    oled.drawFastHLine(62,my,5,W);
  } else if (m==Nervous) {
    int dropY=24+(now/110)%12;
    oled.fillTriangle(112,dropY-4,110,dropY,114,dropY,W);
    oled.fillCircle(112,dropY,2,W);
    oled.drawLine(59,my+1,68,my-1,W);
  } else if (m==Cool || m==Wink || m==Starry) {
    oled.drawFastHLine(59,my,8,W); oled.drawLine(66,my,70,my-3,W);
  }
  else if (m==Wow) oled.drawCircle(64,my,3,W);
  else if (m==Angry) { oled.drawRoundRect(57,my-2,14,5,2,W); oled.drawFastVLine(64,my-1,3,W); }
  else if (m==Happy || m==Excited || m==Sad) {
    for (int i=-6;i<=6;i++) oled.drawPixel(64+i,my+(m==Sad?1:-1)*i*i/12,W);
  } else oled.drawFastHLine(60,my,8,W);
  if (heartBurst) {
    for (int i=0;i<3;i++) {
      int rise=((now-heartStarted)/65+8*i)%26;
      heart(11+i*50+(int)(2*sinf(rise*0.3f)),42-rise);
    }
  }
  if(activity==1) { // Headphones and a floating note
    oled.drawRoundRect(15,4+bob,98,39,17,W);
    oled.fillRect(25,38+bob,80,7,B);
    oled.fillRoundRect(13,22+bob,8,16,3,W);
    oled.fillRoundRect(108,22+bob,8,16,3,W);
    int y=9+(now/350)%3;
    oled.drawFastVLine(121,y,6,W); oled.fillCircle(119,y+6,2,W);
  } else if(activity==2) { // Pulsing AI antenna and circuit traces
    oled.drawFastVLine(64,6,9,W); oled.drawCircle(64,4,2+(now/320)%2,W);
    for(int x : {10,110}) { oled.drawLine(x,39,x+4,43,W); oled.drawFastHLine(x+4,43,6,W); }
  } else if(activity==3) { // Programmer glasses
    oled.drawRoundRect(19,cy-16,40,33,6,W); oled.drawRoundRect(69,cy-16,40,33,6,W);
    oled.drawFastHLine(59,cy-6,10,W); label(108,1,"</>");
  } else if(activity==4) { // A small open book
    oled.drawRect(101,47,11,10,W); oled.drawRect(112,47,11,10,W);
    oled.drawFastHLine(103,50,6,W); oled.drawFastHLine(114,50,6,W);
  } else if(activity==5) { // Visor and controller
    oled.drawFastHLine(22,cy-15,84,W); oled.drawRoundRect(99,47,23,12,4,W);
    oled.drawFastHLine(102,52,6,W); oled.drawFastVLine(105,49,6,W); oled.drawPixel(117,51,W);
  }
  if(hqThinking && now-hqLast<5500) { for(int i=0;i<3;i++) { int r=(int)((now/180)%3)==i?2:1; oled.fillCircle(56+i*8,61,r,W); } }
  if (m==Sleepy) label(108,4,"zZ");
  if (showMood && now-moodAt<1200) center(0,selected<0?"Auto mood":names[selected]);
}
static void header(const char *text);
static void header(const char *text) {
  center(2,text); oled.drawFastHLine(0,12,128,W);
}
static void drawFocus(uint32_t now);
static void drawFocus(uint32_t now) {
  header("FOCUS TIMER");
  uint32_t seconds = (focusTimer.left(now)+999)/1000;
  char digits[12];
  snprintf(digits,sizeof(digits),"%02u:%02u",(unsigned)(seconds/60),(unsigned)(seconds%60));
  oled.setTextSize(3); center(18,digits); oled.setTextSize(1);
  switch (focusTimer.phase) {
    case FocusTimer::Ready: center(45,"2 taps: change time"); center(56,"Hold: start"); break;
    case FocusTimer::Running: center(53,"Hold: pause"); break;
    case FocusTimer::Paused: center(45,"Hold: resume"); center(56,"2 taps: reset"); break;
    case FocusTimer::Finished: center(45,"Session complete"); center(56,"Hold: start again"); break;
  }
}
static void clockPage();
static void clockPage() {
  time_t stamp=time(nullptr); tm local{}, utc{};
  if (stamp<1700000000) {
    header("CLOCK"); center(27,WIFI_NAME[0]?"Waiting for time":"Clock needs Wi-Fi");
    return;
  }
  time_t india=stamp+19800; gmtime_r(&india,&local); gmtime_r(&stamp,&utc);
  char buf[24];
  if (!showDetailPage) {
    strftime(buf,sizeof(buf),"%a, %d %b",&local); center(3,buf);
    strftime(buf,sizeof(buf),"%I:%M",&local);
    oled.setTextSize(3); center(21,buf); oled.setTextSize(1);
    strftime(buf,sizeof(buf),"%p  IST",&local); center(54,buf);
  } else {
    header(eastClocks?"WORLD CLOCK   2/2":"WORLD CLOCK   1/2");
    const char *cities[]={"New Delhi","London","New York"};
    const char *east[]={"Dubai","Singapore","Tokyo"};
    const int offsets[]={4,8,9};
    for (int i=0;i<3;i++) {
      tm city=local;
      if (eastClocks || i) {
        time_t shifted=stamp+3600*(eastClocks?offsets[i]:offsetHours(utc,i==1));
        gmtime_r(&shifted,&city);
      }
      strftime(buf,sizeof(buf),"%H:%M",&city);
      label(4,18+i*15,eastClocks?east[i]:cities[i]); label(91,18+i*15,buf);
    }
  }
}
static void icon(int code,int x,int y);
static void icon(int code,int x,int y) {
  if (code<=1) {
    oled.drawCircle(x,y,5,W);
    for (int i=0;i<8;i++) {
      float a=i*PI/4;
      oled.drawLine(x+7*cosf(a),y+7*sinf(a),x+10*cosf(a),y+10*sinf(a),W);
    }
  } else {
    oled.fillCircle(x-5,y,5,W); oled.fillCircle(x+1,y-3,6,W);
    oled.fillCircle(x+6,y,4,W); oled.fillRect(x-6,y,13,5,W);
    if (code>=51) for (int i=-5;i<=5;i+=5) oled.drawLine(x+i,y+7,x+i-2,y+10,W);
    if (code==45 || code==48) oled.drawFastHLine(x-7,y+8,15,W);
  }
}
static void weatherPage(uint32_t now);
static void weatherPage(uint32_t now) {
  if (showRoom) {
    header("ROOM STATION");
    RoomReading r{};
    if (!roomQueue || xQueuePeek(roomQueue,&r,0)!=pdTRUE) {
      center(27,"Waiting for station");
    } else if (millis()-r.receivedAt >= 10000) {
      center(27,"Station offline");
    } else {
      oled.setCursor(1,18); oled.print("Temp   ");
      if(r.packet.temp100==INT32_MIN) oled.print("--"); else oled.print(r.packet.temp100/100.0,1);
      oled.print(" C");
      oled.setCursor(1,32); oled.print("RH     ");
      if(r.packet.rh100<0) oled.print("--"); else oled.print(r.packet.rh100/100.0,1);
      oled.print(" %");
      oled.setCursor(1,46); oled.print("Light  ");
      if(r.packet.lux<0) oled.print("--"); else oled.print(r.packet.lux);
      oled.print(" lx");
    }
    return;
  }
  header(showDetailPage?"3-DAY FORECAST":"NEW DELHI");
  if (!weather.valid) {
    const char *msg=!WIFI_NAME[0]?"Set Wi-Fi in Settings":
      !wifiOnline()?"Waiting for Wi-Fi":
      time(nullptr)<1700000000?"Waiting for clock":"Fetching weather";
    center(29,msg); return;
  }
  char buf[32];
  if (!showDetailPage) {
    snprintf(buf,sizeof(buf),"%dC",weather.temp);
    oled.setTextSize(3); label(0,22,buf); oled.setTextSize(1);
    icon(weather.code,95,25); label(77,39,sky(weather.code));
    snprintf(buf,sizeof(buf),"Feels %dC   RH %d%%",weather.feels,weather.humidity);
    label(0,54,buf);
  } else {
    for (int i=0;i<3;i++) {
      const Day &d=weather.days[i]; int x=3+i*43;
      label(x,17,d.date+5); icon(d.code,x+13,36);
      snprintf(buf,sizeof(buf),"%d/%d",d.high,d.low); label(x,53,buf);
    }
  }
  if (!wifiOnline() || now-weather.received>900000)
    label(119,2,"*"); // last successful sample
}
static void drawLaptopStats(uint32_t now);
static void drawLaptopStats(uint32_t now) {
  header("LAPTOP STATUS");
  if(!laptopStatsValid || now-laptopStatsAt>6000) { center(27,"Enable stats in HQ"); center(53,"Tap: face"); return; }
  const char* tags[]={"CPU","RAM","GPU","BAT"};
  char value[12];
  for(int i=0;i<4;i++) {
    int y=16+i*11, n=laptopStats[i];
    label(0,y,tags[i]); oled.drawRect(27,y,65,8,W);
    if(n>=0) { oled.fillRect(29,y+2,n*61/100,4,W); snprintf(value,sizeof(value),"%d%%%s",n,i==3&&laptopStats[4]==1?"+":""); }
    else snprintf(value,sizeof(value),"--");
    label(96,y,value);
  }
}
void startOrbi();
void startOrbi() {
  Serial.begin(115200);
  pinMode(TOUCH_PIN,TOUCH_ACTIVE_HIGH?INPUT_PULLDOWN:INPUT_PULLUP);
  Wire.begin(SDA_PIN,SCL_PIN,400000); Wire.setTimeOut(25);
  for (uint8_t addr : {0x3C,0x3D}) {
    if (device(addr) && oled.begin(addr,true)) { displayReady=true; break; }
  }
  if (displayReady) {
    oled.setContrast(32); oled.setTextColor(W); oled.setTextWrap(false);
    oled.clearDisplay(); center(26,"O R B I"); oled.display();
  } else Serial.println("OLED missing: check SDA/SCL and address.");
  prefsReady=gamePrefs.begin("nimo-moon",false);
  if (prefsReady) { moon.best=gamePrefs.getUInt("best",0); glider.best=gamePrefs.getUInt("gliderBest",0); }
  startNetwork(); blinkAt=millis()+2400;
}
static void drawIdle(uint32_t now) {
  if(idleMedia) { memcpy(oled.getBuffer(),videoPixels,1024); return; }
  // Moving low-density fallback, no network or media required.
  int x=22+(int)((now/180)%84), y=25+(int)(9*sinf(now*.0015f));
  oled.drawCircle(x,y,9,W);oled.fillCircle(x+4,y-3,8,B);
  for(int i=0;i<8;i++) oled.drawPixel((i*37+(now/400))%128,5+(i*17)%49,W);
  center(55,"Touch to wake");
}
static void drawWake(uint32_t now) {
  int bob=(int)roundf(sinf(now*.004f));
  if(page==10) {
    for(int x : {39,89}) {oled.drawFastHLine(x-13,31+bob,26,W);oled.drawFastHLine(x-10,32+bob,20,W);}
    oled.drawCircle(64,48,3,W);label(107,8,"zZ");
    center(56,"Touch again");return;
  }
  int m=wakeChoice==0?Wow:wakeChoice==1?Curious:Shy;
  eye(39,27+bob,m,1.f,true,now);eye(89,27+bob,m,1.f,false,now);
  if(wakeChoice==0) oled.drawCircle(64,49,3,W);
  else if(wakeChoice==1) oled.drawFastHLine(59,49,10,W);
  else {oled.drawFastHLine(62,49,5,W);for(int i=0;i<3;i++){oled.drawLine(17+i*4,44,20+i*4,41,W);oled.drawLine(99+i*4,44,102+i*4,41,W);}}
  center(56,wakeChoice==0?"Uh oh!":wakeChoice==1?"Ummmm...":"Shy...");
}
void tickOrbi();
void tickOrbi() {
  uint32_t now=millis();
  pollDesktop(now);
  if(now-hqLast>5500) { hqSync=false; hqThinking=false; if(page==7 || page==8) page=0; laptopStatsValid=false; idleMedia=false; }
  if (focusTimer.finishedNow(now)) { focusNotice = true; noticeAt = now; }
  if (focusNotice && now-noticeAt>=2500) focusNotice = false;
  if (heartBurst && now-heartStarted>=1800) heartBurst = false;
  bool wasDown=touch.down;
  Gesture gesture=touch.poll(digitalRead(TOUCH_PIN)==TOUCH_ACTIVE_HIGH,now);
  if(touch.down || gesture!=None) idleSince=now;
  if(page>=9) {
    if(!wasDown && touch.down) {
      touch.taps=0;touch.held=true; // consume wake press and its release
      if(page==9) {page=10;videoDrawAck=0;videoChunkNext=0;idleMedia=false;}
      else if(page==10) {page=11;wakeAt=now;wakeChoice=wakeStyle==3?random(0,3):wakeStyle;}
    }
    if(page==11 && now-wakeAt>=1600 && !touch.down) {page=0;idleSince=now;}
  } else control(gesture,now);
  if(page!=priorScreen) {if(page==0)idleSince=now;priorScreen=page;}
  if(page==0 && idleDelay && !hqThinking && !touch.down && !touch.raw && !touch.taps && now-idleSince>=idleDelay) enterIdle(now);
  if (page==4) stepGlider(now,!wasDown && touch.down);
  if (page==5) stepMoon(now,!wasDown && touch.down);
  takeWeather(weather);
  if (displayReady && now-painted >= ((page==0 || page>=4)?33u:85u)) {
    painted=now; oled.clearDisplay();
    if (page==0) face(now);
    else if (page==1) clockPage();
    else if (page==2) weatherPage(now);
    else if (page==3) drawFocus(now);
    else if (page==5) drawMoon(now);
    else if (page==4) drawGlider(now);
    else if (page==7) { memcpy(oled.getBuffer(),videoPixels,1024); }
    else if (page==8) drawLaptopStats(now);
    else if (page==9) drawIdle(now);
    else if (page==10 || page==11) drawWake(now);
    else if (page==6) {
      char title[22]; snprintf(title,sizeof(title),"ORBI AI  %d/%d",answerIndex,answerCount);
      header(title);
      for(int r=0;r<4;r++) label(0,15+10*r,answerRows[r]);
      center(55,answerIndex==answerCount?"2 taps: back / Hold":"Tap: next  Hold: exit");
    }
    if (focusNotice && page!=3 && page!=7 && page!=8 && page<9) {
      oled.fillRect(0,49,128,15,B); center(52,"Focus complete!");
    }
    oled.display();
    if(hqSync && (page==7 || page==9) && videoDrawAck) { Serial.printf("VACK %06u\n",videoDrawAck); videoDrawAck=0; }
    if (hqSync && hqPendingAck && page==6) {
      Serial.printf("ACK %d/%d\n",answerIndex,answerCount); hqPendingAck=0;
    }
    if (hqSync && now-hqFrame>=250 && !((page==7 || page==9) && videoChunkNext>0 && now-videoChunkAt<700)) {
      hqFrame=now;
      // Never transmit an AI answer framebuffer. Other screens may be mirrored.
      Serial.printf("SCREEN %d %d %d\n",page,page==6?answerIndex:0,page==6?answerCount:0);
      if(page!=6 && Serial.availableForWrite()>0) {
        const uint8_t *buf=oled.getBuffer();
        if(buf) {
          static char line[2052]; const char hex[]="0123456789abcdef";
          line[0]='F'; line[1]=' ';
          for(int i=0;i<1024;i++) { line[2+2*i]=hex[buf[i]>>4]; line[3+2*i]=hex[buf[i]&15]; }
          line[2050]='\n'; line[2051]=0;
          Serial.write((const uint8_t*)line,2051);
        }
      }
    }
  }
  delay(1);
}

void setup();
void setup() { startOrbi(); }
void loop();
void loop() { tickOrbi(); }
