// WraithUI as a host for scripts (GrayKazu). Shows the pieces a Lua / script binding needs:
//   * create() / set() / build(): a UI from a description, every property checked (an error returns false, lastError() says why);
//   * handles: a stale widget id (removed, slot reused) is detected;
//   * a canvas widget: a bounds-checked 2-bit drawing surface, the bridge to your gfx / 3D code;
//   * an event queue: callbacks are not called inside update(), so a slow script handler cannot freeze drawing.
// Here a tiny "game" runs as the script: the arrow keys (Serial: w a s d) steer a dot, e = fire, q = quit.
#include <CasioST75256.h>
#include <WraithUI.h>

SPIClass lcdSpi(FSPI);
CasioST75256 lcd(14, 10, 11, 12, 13, &lcdSpi);
WraithUI ui(lcd);

uint8_t idCanvas, idScore, idSpin;
uint16_t canvasHandle;
int px = 96, py = 30, score = 0;

// "script side": handles one event, may be slow
void scriptHandle(const WraithUI::Event& e) {
  if (e.kind != WraithUI::Q_WIDGET || e.id != idCanvas) return;
  if (e.ev == WraithUI::EV_KEY) {
    switch (e.value) {
      case WraithUI::KEY_LEFT: px -= 3; break; case WraithUI::KEY_RIGHT: px += 3; break;
      case WraithUI::KEY_UP: py -= 3; break;   case WraithUI::KEY_DOWN: py += 3; break;
      case WraithUI::KEY_OK: score++; break;
    }
    if (px < 2) px = 2; if (px > 189) px = 189; if (py < 2) py = 2; if (py > 59) py = 59;
    ui.canvasClear(idCanvas, 0);
    ui.canvasCircle(idCanvas, px, py, 3, 3, true);                      // all calls are clipped to the canvas
    ui.canvasRect(idCanvas, 0, 0, 192, 54, 2, false);
    char s[16]; snprintf(s, sizeof(s), "score %d", score); ui.setText(idScore, s);
    delay(20);                                                         // a slow handler: the spinner keeps turning
  }
}

void setup() {
  Serial.begin(115200);
  lcd.begin(4000000); lcd.setBlockWrite(true);
  ui.setDeferred(true);                                               // callbacks go to the queue

  // a description of the screen (what a script would pass as a table)
  static const WraithUI::UiNode kids[] = {
    {"label", "text=\"Script demo\" name=title", nullptr, 0},
    {"label", "text=\"score 0\" name=score grow=1", nullptr, 0},
    {"spinner", "name=spin", nullptr, 0} };
  static const WraithUI::UiNode bar = {"row", "name=bar w=192 h=12 gap=4", kids, 3};
  if (ui.build(bar) == WraithUI::NONE) { Serial.println(ui.lastError()); return; }
  idScore = ui.find("score"); idSpin = ui.find("spin");
  ui.set(idSpin, "w", 10); ui.set(idSpin, "h", 10);
  Serial.println(ui.set(idScore, "colour", 3) ? "?" : ui.lastError());     // "unknown property 'colour'"

  idCanvas = ui.canvas(0, 0, 13, 192, 50, true);                       // focusable: it receives the keys
  canvasHandle = ui.handle(idCanvas);                                  // what a script keeps instead of a bare id
  ui.focus(idCanvas); ui.canvasRect(idCanvas, 0, 0, 192, 50, 2, false); ui.canvasCircle(idCanvas, px, py, 3, 3, true);
}

void loop() {
  while (Serial.available()) {
    switch (Serial.read()) {
      case 'w': ui.keyDown(WraithUI::KEY_UP); ui.keyUp(WraithUI::KEY_UP); break;    case 's': ui.keyDown(WraithUI::KEY_DOWN); ui.keyUp(WraithUI::KEY_DOWN); break;
      case 'a': ui.keyDown(WraithUI::KEY_LEFT); ui.keyUp(WraithUI::KEY_LEFT); break; case 'd': ui.keyDown(WraithUI::KEY_RIGHT); ui.keyUp(WraithUI::KEY_RIGHT); break;
      case 'e': ui.keyDown(WraithUI::KEY_OK); ui.keyUp(WraithUI::KEY_OK); break;
    }
  }
  ui.update(millis());                                                // draws every frame, never runs a script
  WraithUI::Event e;
  if (ui.fromHandle(canvasHandle) != WraithUI::NONE && ui.pollEvent(e)) scriptHandle(e);   // one event per loop: a slow handler cannot stall input
}
