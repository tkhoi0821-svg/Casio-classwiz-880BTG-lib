// WraithUI 3 launcher (GrayKazu): status bar, icon grid, permission dialog, context menu, queued toasts, English / Vietnamese
// switch without touching the code, Telex typing, calendar, chart, theme change, feedback hook for a buzzer.
// Keys from the Serial monitor: w/s = up/down, a/d = left/right, e = OK, q = back, h = hold OK (context menu), r = release OK.
#include <CasioST75256.h>
#include <WraithUI.h>
#include <CasioFont_VI_15.h>
#include <CasioFont_SYM_15.h>
#include <CasioSymbols.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
WraithUI ui(lcd);

enum { SCR_HOME, SCR_NOTES, SCR_CAL, SCR_SETTINGS, SCR_STATS };

// All visible texts are keys ("@app.notes"); the language is just a table. A table can also be parsed from a file at run time
// (ui.loadLanguage("de", text)).
const WraithUI::I18nEntry EN[] = {
  {"app.camera", "Camera"}, {"app.notes", "Notes"}, {"app.calendar", "Calendar"}, {"app.settings", "Settings"}, {"app.stats", "Stats"},
  {"title", "Launcher"}, {"lang", "Language"}, {"dark", "Dark mode"}, {"volume", "Volume"}, {"granted", "Camera allowed"}, {"denied", "Camera denied"},
  {"once", "Camera: this time only"}, {"open", "Open"}, {"info", "About this app"}, {"perm.camera", "Camera"}, {"perm.mic", "Microphone"} };
const WraithUI::I18nEntry VI[] = {
  {"app.camera", "Máy ảnh"}, {"app.notes", "Ghi chú"}, {"app.calendar", "Lịch"}, {"app.settings", "Cài đặt"}, {"app.stats", "Thống kê"},
  {"title", "Màn hình chính"}, {"lang", "Ngôn ngữ"}, {"dark", "Chế độ tối"}, {"volume", "Âm lượng"}, {"granted", "Đã cho phép máy ảnh"}, {"denied", "Đã từ chối máy ảnh"},
  {"once", "Máy ảnh: chỉ lần này"}, {"open", "Mở"}, {"info", "Thông tin ứng dụng"}, {"perm.camera", "Máy ảnh"}, {"perm.mic", "Micro"},
  {"perm.allow", "Cho phép"}, {"perm.deny", "Từ chối"}, {"perm.once", "Chỉ lần này"},
  {"edit.select", "Chọn"}, {"edit.select_all", "Chọn tất cả"}, {"edit.copy", "Sao chép"}, {"edit.cut", "Cắt"}, {"edit.paste", "Dán"}, {"edit.clear", "Xóa hết"} };

const WraithUI::IconItem APPS[] = {
  {nullptr, 0, 0, SYM_IMAGE, "@app.camera"}, {nullptr, 0, 0, SYM_EDIT, "@app.notes"}, {nullptr, 0, 0, SYM_CALENDAR, "@app.calendar"},
  {nullptr, 0, 0, SYM_SETTINGS, "@app.settings"}, {nullptr, 0, 0, SYM_SIGNAL, "@app.stats"} };
const char* LANGS[] = {"English", "Tiếng Việt"};
const char* APP_MENU[] = {"@open", "@info"};
int16_t samples[64];
uint8_t idGrid, idNotesIn, idKeys, idCal, idLang, idDark, idVol, idChart;
bool holding = false;

void clockTick(void*) {
  uint32_t s = millis() / 1000; ui.setClock((s / 3600) % 24, (s / 60) % 60);
  static uint8_t b = 90; ui.setStatus(WraithUI::ST_BATTERY, b); if (millis() % 7 == 0 && b > 5) b--;
  ui.chartPush(idChart, (int16_t)(50 + 30 * sin(millis() / 700.0)));
}
void onPermission(int8_t r, void*) {
  if (r == WraithUI::PR_CANCEL) return;
  ui.setStatus(WraithUI::ST_CAMERA, r != WraithUI::PR_DENY);          // the privacy pill stays on while the app uses the camera
  ui.toast(r == WraithUI::PR_ALLOW ? "@granted" : r == WraithUI::PR_ONCE ? "@once" : "@denied", 1400);
  ui.toast("OK", 800);                                                 // toasts queue up and show one after the other
}
void openApp(int index) {
  static const WraithUI::PermReq CAMERA_PERMS[] = {{WraithUI::PK_CAMERA, nullptr}, {WraithUI::PK_MIC, nullptr}};
  if (index == 0) ui.permissionDialog("@app.camera", CAMERA_PERMS, 2, onPermission);
  else ui.push(index == 1 ? SCR_NOTES : index == 2 ? SCR_CAL : index == 3 ? SCR_SETTINGS : SCR_STATS, WraithUI::TR_SLIDE_LEFT, 300);
}
void onGrid(uint8_t id, uint8_t ev, int16_t v, void*) {
  if (ev == WraithUI::EV_CLICK) openApp(v);
  else if (ev == WraithUI::EV_CONTEXT && v == 0) openApp(ui.value(idGrid));
  else if (ev == WraithUI::EV_CONTEXT) ui.msgbox("@info", "Casio ST75256 / WraithUI 3", "OK");
}
void onSettings(uint8_t id, uint8_t ev, int16_t v, void*) {
  if (ev != WraithUI::EV_VALUE) return;
  if (id == idLang) ui.setLanguage(v == 0 ? "en" : "vi");
  else if (id == idDark) ui.setTheme(v ? WraithUI::THEME_DARK : WraithUI::THEME_LIGHT);
}
void onFeedback(uint8_t kind, void*) { Serial.print("beep "); Serial.println(kind); }   // drive a buzzer / vibration motor here

void setup() {
  Serial.begin(115200);
  lcd.begin(4000000); lcd.setBlockWrite(true);
  ui.setDefaultFont(&UFONT_VI_15); ui.addFallbackFont(&UFONT_SYM_15);
  ui.addLanguage("en", EN, sizeof(EN) / sizeof(EN[0])); ui.addLanguage("vi", VI, sizeof(VI) / sizeof(VI[0]));
  ui.setFallbackLanguage("en"); ui.setLanguage("en");
  ui.statusbar(true); ui.setStatusTitle("@title"); ui.setStatus(WraithUI::ST_WIFI, 3); ui.setStatus(WraithUI::ST_BLE, 1); ui.setStatus(WraithUI::ST_BATTERY, 90);
  ui.onFeedback(onFeedback); ui.setFeedbackMask((1 << WraithUI::FB_CLICK) | (1 << WraithUI::FB_ALERT));

  // home: the work area is 192 x 54 below the status bar
  idGrid = ui.iconGrid(SCR_HOME, 0, 0, 192, 54, 5, APPS, 5); ui.on(idGrid, onGrid); ui.setContextMenu(idGrid, APP_MENU, 2);

  // notes: Vietnamese Telex typing ("Vieejt" gives "Việt"), also from the on-screen keyboard
  idNotesIn = ui.input(SCR_NOTES, 0, 0, 192, 100); ui.setTelex(idNotesIn, true);
  idKeys = ui.keyboard(SCR_NOTES, 0, 19, 192, 35, idNotesIn);

  idCal = ui.calendar(SCR_CAL, 0, 0, 192, 54, 2026, 12, 5); ui.setToday(idCal, 2026, 12, 5); ui.markDay(idCal, 24); ui.markDay(idCal, 31);

  // settings are described, not wired call by call: create() + set() check every property
  uint8_t col = ui.create("column", WraithUI::NONE, SCR_SETTINGS); ui.set(col, "w", 192); ui.set(col, "h", 54); ui.set(col, "gap", 2); ui.set(col, "scroll", 1);
  idLang = ui.create("dropdown", col); ui.set(idLang, "items", "English|Tiếng Việt"); ui.set(idLang, "w", 120);
  idDark = ui.create("checkbox", col); ui.set(idDark, "text", "@dark");
  idVol = ui.create("slider", col); ui.set(idVol, "w", 120); ui.set(idVol, "value", 60);
  for (uint8_t id : {idLang, idDark, idVol}) ui.on(id, onSettings);

  for (int i = 0; i < 64; i++) samples[i] = 50;
  idChart = ui.chart(SCR_STATS, 0, 0, 192, 54, samples, 64, 0, 100); ui.setChartType(idChart, WraithUI::CHART_AREA); ui.setChartGrid(idChart, 3, 2, true);
  ui.timer(1000, clockTick);
}

void loop() {
  while (Serial.available()) {
    switch (Serial.read()) {
      case 'w': ui.key(WraithUI::KEY_UP); break;    case 's': ui.key(WraithUI::KEY_DOWN); break;
      case 'a': ui.key(WraithUI::KEY_LEFT); break;  case 'd': ui.key(WraithUI::KEY_RIGHT); break;
      case 'e': ui.key(WraithUI::KEY_OK); break;    case 'q': ui.key(WraithUI::KEY_BACK); break;
      case 'h': ui.keyDown(WraithUI::KEY_OK); break; case 'r': ui.keyUp(WraithUI::KEY_OK); break;
    }
  }
  ui.update(millis());
}
