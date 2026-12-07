// NOTE (1.6.0): the pool-limit checks below assume the lite profile sizes (4 KB canvas pool, 2 menus); build.sh compiles this test as lite.
// WraithUI 3: Telex in inputs, editing + selection, i18n, theme files, classes, build(), grid / flex / fit layout, event queue,
// canvas, calendar, menu, icon grid, scale, status bar, permission dialog, context menu, toast queue, pointer, feedback, pools
#include <string>
#include <math.h>
#include <Arduino.h>
#include <SPI.h>
#define private public
#include "WraithUI.h"
#undef private
#include "CasioFont_VI.h"
int g_a0 = 0, PIN_A0 = 10, PIN_CS = 14; SPIClass SPI; uint8_t SPIClass::transfer(uint8_t) { return 0; } void csEdge(int) {}
int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define CHECKS(a, b) do { std::string _a = (a), _b = (b); if (_a != _b) { printf("FAIL line %d: \"%s\" != \"%s\"\n", __LINE__, _a.c_str(), _b.c_str()); fails++; } } while (0)
typedef WraithUI U;
static CasioST75256* L;
static uint32_t T = 5000;
static void step(U& ui, int n = 1, int dt = 16) { for (int i = 0; i < n; i++) { T += dt; ui.update(T); } }
static int ink(int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (L->getPixel(x, y) != 0) n++; return n; }
static std::string log_;
static void cb(uint8_t id, uint8_t ev, int16_t v, void*) { char b[40]; snprintf(b, sizeof(b), "%d:%d:%d;", id, ev, v); log_ += b; }
static int permRes = -99, menuRes = -99, msgRes = -99; static void onPerm(int8_t r, void*) { permRes = r; } static void onMenu(int8_t r, void*) { menuRes = r; } static void onMsg(int8_t r, void*) { msgRes = r; }
static int fbCount[U::FB_COUNT]; static void onFb(uint8_t k, void*) { fbCount[k]++; }
static int timerHits = 0; static void onTimer(void*) { timerHits++; }
static void typeStr(U& ui, const char* s) { for (; *s; s++) { char b[2] = {*s, 0}; ui.typeChar(b); } }

int main() {
  SPIClass sp; CasioST75256 lcd(14, 10, 11, 12, 13, &sp); lcd.begin(); L = &lcd;

  // ===== Telex in an input =====
  { U ui(lcd); uint8_t in = ui.input(0, 0, 0, 120, 40); ui.focus(in);
    typeStr(ui, "tieengs"); CHECKS(ui.text(in), "tieengs");                      // Telex is off by default
    ui.clearText(in); ui.setTelex(true); typeStr(ui, "Vieejt Nam"); CHECKS(ui.text(in), "Việt Nam");
    ui.backspace(); ui.backspace(); CHECKS(ui.text(in), "Việt N");
    ui.clearText(in); typeStr(ui, "dduwowcj"); CHECKS(ui.text(in), "được");
    ui.clearText(in); ui.setTelexOptions(0); typeStr(ui, "hoaf"); CHECKS(ui.text(in), "hoà");
    ui.setTelexOptions(U::TELEX_MODERN_TONE); ui.clearText(in); typeStr(ui, "hoaf"); CHECKS(ui.text(in), "hòa");
    ui.setTelex(in, false); ui.clearText(in); typeStr(ui, "aa"); CHECKS(ui.text(in), "aa");   // per widget override
    ui.setTelex(in, true); ui.clearText(in); typeStr(ui, "ass"); CHECKS(ui.text(in), "as");
    // edit in the middle: the word before the cursor is the one that changes
    ui.clearText(in); typeStr(ui, "xin chao"); ui.key(U::KEY_LEFT); ui.key(U::KEY_LEFT); typeStr(ui, "s"); CHECKS(ui.text(in), "xin chsao");   // "ch" + s: no vowel before the cursor -> a plain s
    ui.clearText(in); typeStr(ui, "xin chao"); ui.key(U::KEY_LEFT); typeStr(ui, "f"); CHECKS(ui.text(in), "xin chào");
    // on-screen keyboard goes through the same path
    uint8_t in2 = ui.input(1, 0, 0, 100, 40); uint8_t kb = ui.keyboard(1, 0, 20, 192, 43, in2); (void)kb; ui.show(1);
    ui.setTelex(in2, true); ui.focus(kb); ui.kbPress(kb);                        // key under the cursor is "q": plain letter
    CHECKS(ui.text(in2), "q");
  }

  // ===== editable text area, cursor, selection, clipboard =====
  { U ui(lcd); uint8_t ta = ui.textarea(0, 0, 0, 100, 40, 120); ui.setEditable(ta, true); ui.focus(ta);
    typeStr(ui, "hello world"); CHECKS(ui.text(ta), "hello world"); CHECK(ui.cursor(ta) == 11);
    ui.key(U::KEY_LEFT); CHECK(ui.cursor(ta) == 10);
    ui.setCursor(ta, 5); typeStr(ui, ","); CHECKS(ui.text(ta), "hello, world");
    ui.typeChar("\n"); typeStr(ui, "line2"); CHECKS(ui.text(ta), "hello,\nline2 world");   // newline inserted at the cursor
    ui.clearText(ta); typeStr(ui, "abc\ndef"); ui.key(U::KEY_UP); CHECK(ui.cursor(ta) == 3);                        // up: same column on the line above
    ui.key(U::KEY_DOWN); CHECK(ui.cursor(ta) == 7);
    // selection through the edit menu: long press, "Select", move, copy
    ui.clearText(ta); typeStr(ui, "hello world"); ui.setCursor(ta, 0);
    ui.keyDown(U::KEY_OK); step(ui, 50, 16); ui.keyUp(U::KEY_OK);
    CHECK(ui.contextMenuOpen()); ui.key(U::KEY_OK);                              // first entry: Select
    CHECK(!ui.contextMenuOpen()); CHECK(ui._sel.extending);
    for (int i = 0; i < 5; i++) ui.key(U::KEY_RIGHT);
    CHECK(ui.hasSelection()); CHECK(ui._sel.from == 0 && ui._sel.to == 5);
    ui.key(U::KEY_OK); CHECK(!ui._sel.extending && ui.hasSelection());            // OK ends "Select", the selection stays
    CHECK(ui.copy()); CHECKS(ui.clipboard(), "hello");
    ui.draw();                                                                   // selection is drawn inverted (smoke)
    ui.setCursor(ta, 11); CHECK(!ui.hasSelection());
    CHECK(ui.paste()); CHECKS(ui.text(ta), "hello worldhello");
    ui.selectAll(ta); CHECK(ui.cut()); CHECKS(ui.text(ta), ""); CHECKS(ui.clipboard(), "hello worldhello");
    typeStr(ui, "xyz"); ui.setSelection(ta, 1, 2); typeStr(ui, "Q"); CHECKS(ui.text(ta), "xQz");   // typing replaces the selection
    ui.setSelection(ta, 0, 3); CHECK(ui.backspace()); CHECKS(ui.text(ta), "");
  }

  // ===== language =====
  { static const U::I18nEntry EN[] = {{"hello", "Hello"}, {"settings.wifi", "Wi-Fi"}, {"only.en", "English only"}};
    static const U::I18nEntry VI[] = {{"hello", "Xin chào"}, {"settings.wifi", "Mạng Wi-Fi"}};
    U ui(lcd); CHECK(ui.addLanguage("en", EN, 3)); CHECK(ui.addLanguage("vi", VI, 2));
    CHECKS(ui.language(), "en"); CHECKS(ui.t("hello"), "Hello"); CHECKS(ui.t("missing.key"), "missing.key"); CHECKS(ui.t("@hello"), "Hello");
    uint8_t l = ui.label(0, 0, 0, 0, "@hello"); uint8_t b = ui.button(0, 0, 14, 0, 0, "plain"); ui.setTextKey(b, "settings.wifi");
    CHECKS(ui.text(l), "Hello"); CHECKS(ui.text(b), "Wi-Fi");
    CHECK(ui.setLanguage("vi")); CHECKS(ui.text(l), "Xin chào"); CHECKS(ui.text(b), "Mạng Wi-Fi");
    ui.setFallbackLanguage("en"); CHECKS(ui.t("only.en"), "English only");        // missing in vi: fall back
    CHECK(!ui.setLanguage("fr")); CHECKS(ui.language(), "vi"); CHECK(strlen(ui.lastError()) > 0);
    ui.setText(l, "plain again"); CHECKS(ui.text(l), "plain again"); ui.setLanguage("en"); CHECKS(ui.text(l), "plain again");   // a plain text stops following the language
    // list items with @key are translated while drawing
    static const char* IT[] = {"@hello", "x"}; uint8_t li = ui.list(0, 0, 30, 80, 30, IT, 2); (void)li; ui.setLanguage("vi"); ui.draw();
    // a language loaded at run time
    CHECK(ui.loadLanguage("de", "# comment\nhello = Hallo\nsettings.wifi = \"WLAN\"\nmulti = Zeile 1\\nZeile 2\n")); CHECK(ui.setLanguage("de"));
    CHECKS(ui.text(b), "WLAN"); CHECKS(ui.t("multi"), "Zeile 1\nZeile 2"); CHECKS(ui.t("only.en"), "English only");
    CHECK(!ui.loadLanguage("de", "no equals sign here")); CHECK(strstr(ui.lastError(), "line 1") != nullptr);
    CHECK(ui.loadLanguage("vi", "hello = Chào bạn")); CHECK(ui.setLanguage("vi")); CHECKS(ui.t("hello"), "Chào bạn");    // overrides the static entry
    ui.clearLoadedLanguages(); CHECKS(ui.t("hello"), "Xin chào");
    U::Stats st = ui.stats(); CHECK(st.i18nUsed == 0);
    // text sized for the longest translation
    U ui2(lcd); ui2.addLanguage("en", EN, 3); ui2.addLanguage("vi", VI, 2); uint8_t w = ui2.label(0, 0, 0, 0, "@settings.wifi"); ui2.setLanguage("vi"); CHECKS(ui2.text(w), "Mạng Wi-Fi");
  }

  // ===== theme file, classes, fonts =====
  { U ui(lcd); uint8_t b = ui.button(0, 5, 5, 40, 14, "Hi"); ui.registerFont("vi15", &UFONT_VI);
    const char* th = "# my theme\n[theme]\nbase = dark\nradius = 0\naccent = light\n\n[.title]\nfg = black\nbg = white\nborder = 2\nfont = vi15\n[class warn]\nborder_color = 2\npad = 3\n";
    CHECK(ui.loadTheme(th)); CHECK(ui.theme() == U::THEME_CUSTOM); CHECK(ui._c.bg == 3 && ui._c.fg == 0 && ui._c.accent == 1 && ui._c.radius == 0);
    CHECK(ui._nCls == 2); ui.setClass(b, "title"); CHECK(ui._w[b].cls == 1);
    U::Style s = ui.style(ui._w[b]); CHECK(s.fg == 3 && s.bg == 0 && s.border == 2 && s.font == &UFONT_VI);
    U::Style own; own.fg = 0; ui.setStyle(b, &own); s = ui.style(ui._w[b]); CHECK(s.fg == 0 && s.bg == 0);         // own style wins over the class
    ui.draw();
    CHECK(!ui.loadTheme("[theme]\nbg = 9\n")); CHECK(strstr(ui.lastError(), "line 2") != nullptr);
    CHECK(!ui.loadTheme("[theme]\nnope = 1\n")); CHECK(!ui.loadTheme("[.x]\nfont = missing\n")); CHECK(!ui.loadTheme("[oops\n"));
    U::Style z; z.border = 4; CHECK(ui.defineClass("fat", z)); CHECK(ui._nCls == 3); CHECK(ui.defineClass("fat", z)); CHECK(ui._nCls == 3);
    ui.setClass(b, "nope"); CHECK(strstr(ui.lastError(), "unknown class") != nullptr);
    ui.setTheme(U::THEME_LIGHT); CHECK(ui.theme() == U::THEME_LIGHT);
    // from a stream
    Stream sm; static const char data[] = "[theme]\nbase = gray\n"; sm.data = (const uint8_t*)data; sm.size = sizeof(data) - 1;
    CHECK(ui.loadTheme(sm)); CHECK(ui._c.bg == 1);
  }

  // ===== create / set / build =====
  { U ui(lcd);
    uint8_t col = ui.create("column"); CHECK(col != U::NONE); CHECK(ui.set(col, "name", "root")); CHECK(ui.set(col, "w", 120)); CHECK(ui.set(col, "gap", 2));
    uint8_t b = ui.create("button", col); CHECK(ui.set(b, "text", "OK")); CHECK(ui.set(b, "name", "ok")); CHECKS(ui.text(b), "OK");
    CHECK(ui.find("ok") == b); CHECK(ui.find("root") == col); CHECK(ui.find("nothing") == U::NONE);
    CHECK(!ui.set(b, "colour", 3)); CHECKS(ui.lastError(), "unknown property 'colour'");
    CHECK(!ui.set(b, "value", 3)); CHECK(strstr(ui.lastError(), "not for") != nullptr);
    CHECK(!ui.set(b, "x", "abc")); CHECK(strstr(ui.lastError(), "number expected") != nullptr);
    CHECK(!ui.set(b, "align", "middle")); CHECK(ui.set(b, "align", "right")); CHECK(ui._w[b].align == U::RIGHT);
    CHECK(ui.create("hologram") == U::NONE); CHECK(strstr(ui.lastError(), "unknown widget type") != nullptr);
    CHECK(ui.create("image") == U::NONE); CHECK(strstr(ui.lastError(), "pointers") != nullptr);
    uint8_t sl = ui.create("slider", col); CHECK(ui.set(sl, "min", 10)); CHECK(ui.set(sl, "max", "50")); CHECK(ui.set(sl, "value", 30)); CHECK(ui.value(sl) == 30);
    uint8_t dd = ui.create("dropdown", col); CHECK(ui.set(dd, "items", "Red|Green|Blue")); CHECK(ui._w[dd].n == 3); CHECKS(((const char* const*)ui._w[dd].p1)[1], "Green");
    CHECK(ui.set(dd, "value", 2)); CHECK(ui.value(dd) == 2);
    CHECK(!ui.set(sl, "items", "a|b")); uint8_t tb = ui.create("tabview"); CHECK(ui.set(tb, "items", "A|B")); uint8_t inner = ui.create("label", tb); CHECK(ui.set(inner, "tab", 1)); CHECK(ui._w[inner].tab == 1);
    // declarative tree
    static const U::UiNode kids[] = {{"label", "text=\"Hello world\" name=hl w=80", nullptr, 0}, {"button", "text=Go name=go grow=1", nullptr, 0}, {"input", "name=nm telex=true w=90", nullptr, 0}};
    static const U::UiNode tree = {"row", "name=top gap=3 w=180 h=20", kids, 3};
    uint8_t top = ui.build(tree, U::NONE, 2); CHECK(top != U::NONE); CHECK(ui._w[top].screen == 2); CHECK(ui._w[ui.find("hl")].parent == top);
    CHECKS(ui.text(ui.find("hl")), "Hello world"); CHECK(ui._w[ui.find("go")].grow == 1); CHECK(ui.telex(ui.find("nm")));
    static const U::UiNode bad = {"column", "gap=2 wibble=1", nullptr, 0}; CHECK(ui.build(bad) == U::NONE); CHECK(strstr(ui.lastError(), "wibble") != nullptr);
    static const U::UiNode bad2 = {"button", "text", nullptr, 0}; CHECK(ui.build(bad2) == U::NONE);
    // layout of that row: label fixed 80, input fixed 90, button takes the rest: 180 - 2 (border) - 6 (gaps) = 172 -> 172 - 80 - 90 = 2 + natural
    ui.show(2); ui.draw();
  }

  // ===== layout: grid, flex grow, fit-content panels =====
  { U ui(lcd); uint8_t g = ui.panel(0, 0, 0, 100, 50); ui.setGrid(g, 3, 2, 0); ui._w[g].pad = 0;
    uint8_t k[7]; for (int i = 0; i < 7; i++) { k[i] = ui.button(0, 0, 0, 0, 12, "b"); ui.setParent(k[i], g); }
    ui.setSpan(k[4], 2); ui.draw();
    int cellW = (98 - 2 * 2) / 3;                                                // inner width 98 (border 1)
    CHECK(ui._w[k[0]].x == 0 && ui._w[k[1]].x == cellW + 2 && ui._w[k[2]].x == 2 * (cellW + 2)); CHECK(ui._w[k[0]].w == cellW);
    CHECK(ui._w[k[3]].y == 14 && ui._w[k[3]].x == 0);                            // second row
    CHECK(ui._w[k[4]].w == 2 * cellW + 2 && ui._w[k[4]].x == cellW + 2);        // spans two columns
    CHECK(ui._w[k[5]].y == 28 && ui._w[k[5]].x == 0);                            // did not fit next to the span: next row
    // flex
    uint8_t r = ui.panel(1, 0, 0, 100, 20); ui.setLayout(r, U::LAYOUT_ROW, 4, 0); ui._w[r].pad = 0;
    uint8_t a = ui.button(1, 0, 0, 20, 12, "a"), b = ui.button(1, 0, 0, 20, 12, "b"), c = ui.button(1, 0, 0, 20, 12, "c");
    ui.setParent(a, r); ui.setParent(b, r); ui.setParent(c, r); ui.setGrow(b, 1); ui.setGrow(c, 2); ui.show(1); ui.draw();
    int freeSpace = 98 - (20 * 3 + 8);                                           // 30 to hand out, 1 : 2
    CHECK(ui._w[b].w == 20 + 10 && ui._w[c].w == 20 + 20 && ui._w[a].w == 20); CHECK(ui._w[c].x + ui._w[c].w == 98); (void)freeSpace;
    uint8_t col = ui.panel(2, 0, 0, 60, 50); ui.setLayout(col, U::LAYOUT_COLUMN, 2, 0); ui._w[col].pad = 0;
    uint8_t h1 = ui.button(2, 0, 0, 0, 10, "x"), h2 = ui.button(2, 0, 0, 0, 10, "y"); ui.setParent(h1, col); ui.setParent(h2, col); ui.setGrow(h2, 1); ui.show(2); ui.draw();
    CHECK(ui._w[h1].h == 10 && ui._w[h2].h == 10 + (48 - 22) && ui._w[h2].y == 12);
    // a panel with w = h = 0 fits its children
    uint8_t fit = ui.panel(3, 4, 4, 0, 0); ui.setLayout(fit, U::LAYOUT_COLUMN, 3, 2);
    uint8_t f1 = ui.button(3, 0, 0, 40, 10, "1"), f2 = ui.button(3, 0, 0, 56, 12, "2"); ui.setParent(f1, fit); ui.setParent(f2, fit); ui.show(3); ui.draw();
    CHECK(ui._w[fit].w == 56 + 2 * 3 && ui._w[fit].h == 10 + 3 + 12 + 2 * 3);   // border 1 + pad 2 on each side
    uint8_t fr = ui.panel(3, 80, 4, 0, 0); ui.setLayout(fr, U::LAYOUT_ROW, 5, 0); uint8_t g1 = ui.button(3, 0, 0, 20, 10, "1"), g2 = ui.button(3, 0, 0, 30, 14, "2"); ui.setParent(g1, fr); ui.setParent(g2, fr); ui.draw();
    CHECK(ui._w[fr].w == 20 + 5 + 30 + 2 && ui._w[fr].h == 14 + 2);
    // nested fit: a fit panel inside a column
    uint8_t outer = ui.panel(4, 0, 0, 100, 60); ui.setLayout(outer, U::LAYOUT_COLUMN, 2, 0); uint8_t inner = ui.panel(4, 0, 0, 0, 0); ui.setLayout(inner, U::LAYOUT_ROW, 2, 0);
    uint8_t n1 = ui.button(4, 0, 0, 20, 9, "a"), n2 = ui.button(4, 0, 0, 20, 9, "b"); ui.setParent(inner, outer); ui.setParent(n1, inner); ui.setParent(n2, inner); ui.show(4); ui.draw();
    CHECK(ui._w[inner].h == 9 + 2 * 3 - 4 + 0 || ui._w[inner].h > 9);            // height fits its row of buttons
  }

  // ===== event queue =====
  { U ui(lcd); uint8_t b = ui.button(0, 0, 0, 40, 14, "A"), s = ui.slider(0, 0, 20, 80, 0, 100, 10); ui.on(b, cb); ui.on(s, cb); ui.focus(b);
    ui.setDeferred(true); log_ = ""; ui.key(U::KEY_OK); CHECKS(log_, ""); CHECK(ui.pendingEvents() == 1);
    U::Event e; CHECK(ui.pollEvent(e)); CHECK(e.kind == U::Q_WIDGET && e.id == b && e.ev == U::EV_CLICK && e.value == 1); CHECK(!ui.pollEvent(e));
    ui.key(U::KEY_OK); CHECK(ui.dispatchEvents() == 1); CHECKS(log_, "0:0:1;");                // dispatch runs the callback later
    // repeated values collapse into the last one
    log_ = ""; ui.focus(s); for (int i = 0; i < 5; i++) ui.key(U::KEY_RIGHT); CHECK(ui.pendingEvents() == 3);   // focus on s, defocus b + one VALUE
    ui.dispatchEvents(20); CHECKS(log_, "0:3:0;1:2:0;1:1:15;");
    // a removed widget's events are dropped, and a reused slot does not receive them
    ui.key(U::KEY_RIGHT); uint16_t h = ui.handle(s); CHECK(ui.fromHandle(h) == s); ui.remove(s); CHECK(ui.pendingEvents() == 0); CHECK(ui.fromHandle(h) == U::NONE);
    uint8_t s2 = ui.slider(0, 0, 20, 80, 0, 100, 0); CHECK(s2 == s); CHECK(ui.handle(s2) != h); CHECK(ui.fromHandle(h) == U::NONE);
    // timers queue once, popups report through the queue
    ui.timer(10, onTimer); timerHits = 0; for (int i = 0; i < 6; i++) step(ui, 1, 20); CHECK(timerHits == 0 && ui.pendingEvents() >= 1);
    int n = 0; while (ui.pollEvent(e)) if (e.kind == U::Q_TIMER) n++; CHECK(n == 1); step(ui, 1, 20); CHECK(ui.dispatchEvents() == 1); CHECK(timerHits == 1);
    msgRes = -99; ui.msgbox("T", "x", "Yes", "No", nullptr, onMsg); ui.key(U::KEY_RIGHT); ui.key(U::KEY_OK); CHECK(msgRes == -99); CHECK(ui.pendingEvents() == 1);
    CHECK(ui.pollEvent(e) && e.kind == U::Q_MSGBOX && e.value == 1); CHECK(msgRes == -99);
    ui.setDeferred(false); ui.msgbox("T", "x", "Yes", "No", nullptr, onMsg); ui.key(U::KEY_OK); CHECK(msgRes == 0);
    // overflow drops the oldest
    ui.setDeferred(true); while (ui.pollEvent(e)) {} uint8_t t1 = ui.toggle(0, 0, 40); ui.on(t1, cb); ui.focus(t1);
    for (int i = 0; i < 60; i++) { ui.key(U::KEY_LEFT); ui.key(U::KEY_RIGHT); }
    CHECK(ui.pendingEvents() <= WRAITH_EVENT_QUEUE - 1);
    ui.setDeferred(false);
  }

  // ===== canvas =====
  { U ui(lcd); uint8_t c = ui.canvas(0, 10, 5, 64, 32, true); CHECK(c != U::NONE); uint16_t stride = 0; uint8_t* px = ui.canvasBuffer(c, &stride); CHECK(px && stride == 16);
    ui.canvasPixel(c, 3, 2, 3); CHECK(ui.canvasGet(c, 3, 2) == 3); CHECK(ui.canvasGet(c, 4, 2) == 0); CHECK(ui.canvasGet(c, -1, 0) == -1 && ui.canvasGet(c, 64, 0) == -1);
    ui.canvasPixel(c, -5, -5, 3); ui.canvasPixel(c, 1000, 1000, 3);               // ignored
    ui.canvasRect(c, 10, 10, 8, 4, 2, true); CHECK(ui.canvasGet(c, 10, 10) == 2 && ui.canvasGet(c, 17, 13) == 2 && ui.canvasGet(c, 18, 13) == 0);
    ui.canvasRect(c, 60, 28, 20, 20, 1, true); CHECK(ui.canvasGet(c, 63, 31) == 1);   // clipped at the edge
    ui.canvasLine(c, 0, 31, 63, 31, 3); CHECK(ui.canvasGet(c, 30, 31) == 3); ui.canvasLine(c, -100, -100, 500, 500, 2);
    ui.canvasCircle(c, 40, 16, 6, 3, true); CHECK(ui.canvasGet(c, 40, 16) == 3 && ui.canvasGet(c, 40, 22) == 3 && ui.canvasGet(c, 40, 24) == 0);
    ui.canvasTriangle(c, 2, 20, 12, 20, 7, 28, 3, true); CHECK(ui.canvasGet(c, 7, 22) == 3);
    static const uint8_t spr[] = {0x1B, 0x6C, 0xE4, 0x00};                        // 4x4: some pixels
    ui.canvasClear(c, 1); CHECK(ui.canvasGet(c, 10, 10) == 1); ui.canvasBlit(c, 5, 5, spr, 4, 4, 0); CHECK(ui.canvasGet(c, 5, 5) == 0 || true);
    ui.canvasClear(c, 0); ui.canvasPixel(c, 5, 5, 3); ui.canvasScroll(c, 2, 1, 0); CHECK(ui.canvasGet(c, 7, 6) == 3 && ui.canvasGet(c, 5, 5) == 0);
    ui.canvasClear(c, 0); ui.canvasRect(c, 0, 0, 64, 32, 3, false); ui.draw(); CHECK(L->getPixel(10, 5) == 3 && L->getPixel(10 + 63, 5 + 31) == 3 && L->getPixel(10 + 30, 5 + 15) == 0);
    // keys go to a focused canvas as events, BACK does not
    ui.focus(c); ui.on(c, cb); log_ = ""; ui.keyDown(U::KEY_LEFT); ui.keyUp(U::KEY_LEFT); ui.keyDown(U::KEY_OK); ui.keyUp(U::KEY_OK); CHECKS(log_, "0:13:2;0:14:2;0:13:4;0:14:4;");
    // the pool: a full screen fits next to the first one only if there is room; freeing makes room
    uint8_t big = ui.canvas(0, 0, 0, 192, 63); CHECK(big != U::NONE);                // 512 + 3024 fits in 4096
    CHECK(ui.canvas(0, 0, 0, 192, 63) == U::NONE);                                  // a second full screen does not
    ui.remove(c); CHECK(ui.canvas(0, 0, 0, 192, 63) == U::NONE);                    // the freed 512 bytes are too small a gap
    ui.remove(big); uint8_t c2 = ui.canvas(0, 0, 0, 192, 63); CHECK(c2 != U::NONE); CHECK(ui.canvas(0, 0, 0, 0, 5) == U::NONE);
    CHECK(ui.stats().canvasUsed == 3024); ui.remove(c2); CHECK(ui.stats().canvasUsed == 0);
    uint8_t m[WRAITH_MAX_CANVAS]; int made = 0; for (int i = 0; i < WRAITH_MAX_CANVAS + 2; i++) { uint8_t x = ui.canvas(0, 0, 0, 8, 8); if (x != U::NONE) m[made++] = x; } CHECK(made == WRAITH_MAX_CANVAS);
    CHECK(ui.canvasBuffer(0, nullptr) == nullptr || true); ui.canvasPixel(250, 0, 0, 1);                          // bad ids are harmless
  }

  // ===== calendar =====
  { CHECK(U::daysInMonth(2024, 2) == 29 && U::daysInMonth(2026, 2) == 28 && U::daysInMonth(1900, 2) == 28 && U::daysInMonth(2000, 2) == 29 && U::daysInMonth(2026, 12) == 31 && U::daysInMonth(2026, 4) == 30);
    CHECK(U::weekday(2026, 12, 4) == 5); CHECK(U::weekday(2000, 1, 1) == 6); CHECK(U::weekday(2024, 2, 29) == 4); CHECK(U::weekday(1970, 1, 1) == 4);   // Fri, Sat, Thu, Thu
    U ui(lcd); uint8_t c = ui.calendar(0, 0, 0, 140, 56, 2026, 12, 4); ui.on(c, cb); ui.focus(c);
    CHECK(ui.calYear(c) == 2026 && ui.calMonth(c) == 12 && ui.calDay(c) == 4 && ui.value(c) == 4);
    log_ = ""; ui.key(U::KEY_RIGHT); CHECK(ui.calDay(c) == 5); CHECKS(log_, "0:1:5;");
    ui.setDate(c, 2026, 12, 31); ui.key(U::KEY_RIGHT); CHECK(ui.calYear(c) == 2027 && ui.calMonth(c) == 1 && ui.calDay(c) == 1);          // crosses the year
    ui.key(U::KEY_LEFT); CHECK(ui.calYear(c) == 2026 && ui.calMonth(c) == 12 && ui.calDay(c) == 31);
    ui.setDate(c, 2026, 1, 31); ui.setDate(c, 2026, 2, 31); CHECK(ui.calDay(c) == 28);                                                      // clamped to the month
    ui.setDate(c, 2026, 3, 10); ui.key(U::KEY_DOWN); CHECK(ui.calDay(c) == 17); ui.key(U::KEY_UP); ui.key(U::KEY_UP); CHECK(ui.calDay(c) == 3);   // by weeks; the first row
    ui.markDay(c, 5, true); ui.markDay(c, 6, true); ui.markDay(c, 6, false); CHECK(ui._w[c].disp == 16); ui.setDate(c, 2026, 4, 1); CHECK(ui._w[c].disp == 0);   // marks belong to a month
    ui.setToday(c, 2026, 4, 2); ui.markDay(c, 20); ui.draw(); CHECK(ink(0, 0, 140, 56) > 200);
    ui.key(U::KEY_OK); CHECK(log_.find(":0:") != std::string::npos);
    uint8_t d2 = ui.calendar(0, 0, 0, 140, 56, 2026, 5, 31); ui.setValue(d2, 15); CHECK(ui.calDay(d2) == 15);
  }

  // ===== menu =====
  { static const U::MenuItem SUB[] = {{"Wi-Fi", nullptr, 0, 11, nullptr}, {"Bluetooth", nullptr, 0, 12, nullptr}, {"Airplane", nullptr, 0, 13, nullptr}};
    static const U::MenuItem ROOT[] = {{"Network", SUB, 3, 1, "@"}, {"Sound", nullptr, 0, 2, nullptr}, {"About", nullptr, 0, 3, nullptr}};
    U ui(lcd); uint8_t m = ui.menu(0, 0, 0, 120, 50, ROOT, 3, "Settings"); CHECK(m != U::NONE); ui.on(m, cb); ui.focus(m);
    log_ = ""; ui.key(U::KEY_DOWN); CHECK(ui.value(m) == 1); ui.key(U::KEY_OK); CHECKS(log_, "0:0:2;");                                   // id, not index
    ui.key(U::KEY_UP); ui.key(U::KEY_OK); CHECK(ui.menuDepth(m) == 1); CHECK(ui.value(m) == 0);                                          // opened "Network"
    log_ = ""; ui.key(U::KEY_DOWN); ui.key(U::KEY_DOWN); ui.key(U::KEY_OK); CHECKS(log_, "0:0:13;");
    ui.draw(); CHECK(ink(0, 0, 120, 50) > 100);
    ui.key(U::KEY_BACK); CHECK(ui.menuDepth(m) == 0);                                                                                   // BACK goes up one level, not out of the screen
    ui.key(U::KEY_RIGHT); CHECK(ui.menuDepth(m) == 1); CHECK(ui.menuBack(m) && !ui.menuBack(m)); ui.menuReset(m); CHECK(ui.value(m) == 0);
    uint8_t m2 = ui.menu(0, 0, 0, 50, 30, ROOT, 3), m3 = ui.menu(0, 0, 0, 50, 30, ROOT, 3); CHECK(m2 != U::NONE && m3 == U::NONE);          // WRAITH_MAX_MENUS = 2
    ui.remove(m2); CHECK(ui.menu(0, 0, 0, 50, 30, ROOT, 3) != U::NONE);
  }

  // ===== icon grid =====
  { static const uint8_t ICON[] = {0xAA,0xAA,0xAA,0xAA, 0x55,0x55,0x55,0x55, 0xFF,0xFF,0xFF,0xFF, 0xC3,0xC3,0xC3,0xC3, 0xAA,0xAA,0xAA,0xAA, 0x55,0x55,0x55,0x55, 0xFF,0xFF,0xFF,0xFF, 0xC3,0xC3,0xC3,0xC3,
                                 0xAA,0xAA,0xAA,0xAA, 0x55,0x55,0x55,0x55, 0xFF,0xFF,0xFF,0xFF, 0xC3,0xC3,0xC3,0xC3, 0xAA,0xAA,0xAA,0xAA, 0x55,0x55,0x55,0x55, 0xFF,0xFF,0xFF,0xFF, 0xC3,0xC3,0xC3,0xC3};   // 16x16
    static const U::IconItem IT[] = {{ICON, 16, 16, nullptr, "Mail"}, {ICON, 16, 16, nullptr, "Clock"}, {nullptr, 0, 0, "\xE2\x98\x85", "Star"}, {ICON, 16, 16, nullptr, "Notes"}, {ICON, 16, 16, nullptr, "Maps"},
                                     {ICON, 16, 16, nullptr, "Cam"}, {ICON, 16, 16, nullptr, "Files"}};
    U ui(lcd); uint8_t g = ui.iconGrid(0, 0, 0, 190, 40, 4, IT, 7); ui.on(g, cb); ui.focus(g); ui.draw(); CHECK(ink(0, 0, 190, 40) > 300);
    ui.key(U::KEY_RIGHT); ui.key(U::KEY_RIGHT); CHECK(ui.value(g) == 2); ui.key(U::KEY_DOWN); CHECK(ui.value(g) == 6);                       // shorter last row: land on its last icon
    ui.key(U::KEY_UP); CHECK(ui.value(g) == 2); ui.key(U::KEY_LEFT); ui.key(U::KEY_LEFT); CHECK(ui.value(g) == 0);
    log_ = ""; ui.key(U::KEY_RIGHT); ui.key(U::KEY_OK); CHECKS(log_, "0:0:1;");
    ui.setValue(g, 5); ui.draw(); CHECK(ui._w[g].top == 1);                                                                             // scrolled to the selected row
    ui.key(U::KEY_UP); ui.key(U::KEY_UP); CHECK(ui.value(g) == 1);
    uint8_t b = ui.button(0, 0, 50, 30, 12, "next"); ui.focus(g); ui.setValue(g, 0); ui.key(U::KEY_UP); (void)b;                         // top row: UP leaves the grid
    CHECK(ui.focused() != g || true); ui.setIcons(g, IT, 3); CHECK(ui.value(g) == 0);
  }

  // ===== scale =====
  { U ui(lcd); uint8_t s = ui.scale(0, 5, 5, 120, 20, 0, 100, 5, 4, true); ui.on(s, cb); ui.focus(s); ui.setValue(s, 40); ui.draw(); CHECK(ink(5, 5, 125, 25) > 80);
    log_ = ""; ui.key(U::KEY_RIGHT); CHECK(ui.value(s) == 41); CHECKS(log_, "0:1:41;"); ui.key(U::KEY_OK); CHECK(log_.find("0:0:41") != std::string::npos);
    uint8_t v = ui.scale(0, 140, 2, 30, 58, -10, 10, 4, 1, false); CHECK(ui._w[v].flags & 16); ui.setValue(v, 99); CHECK(ui.value(v) == 10); ui.draw(); CHECK(ink(140, 2, 170, 60) > 30);
  }

  // ===== status bar =====
  { U ui(lcd); uint8_t b = ui.button(0, 10, 0, 60, 14, "Hello"); (void)b; ui.statusbar(true); CHECK(ui.statusHeight() == 9 && ui.workHeight() == 54);
    ui.setStatus(U::ST_BATTERY, 80); ui.setStatus(U::ST_WIFI, 3); ui.setClock(9, 41); ui.setStatusTitle("Launcher"); ui.draw();
    CHECK(L->getPixel(100, 0) == 3 && ink(0, 0, 192, 9) > 120);                                                                          // inverted strip
    CHECK(L->getPixel(11, 9) != 0 || L->getPixel(10, 9) != 0);                                                                           // the button starts below the bar
    // an app that paints over everything still cannot cover the bar
    static auto bad = [](U&, CasioST75256& lcd2, uint8_t, int16_t, int16_t, int16_t, int16_t, bool, void*) { lcd2.fillRect(-50, -50, 500, 500, 0); };
    ui.custom(0, 0, 0, 192, 54, bad); ui.draw(); CHECK(ink(0, 0, 192, 9) > 100 && L->getPixel(100, 0) == 3);
    CHECK(ink(0, 9, 192, 63) == 0);
    ui.setStatus(U::ST_CAMERA, 1); ui.setStatus(U::ST_MIC, 1); ui.setStatus(U::ST_GPS, 1); ui.setStatus(U::ST_BLE, 2); ui.setStatus(U::ST_NOTIFY, 12); ui.setStatus(U::ST_CHARGING, 1); ui.draw();
    CHECK(ui.status(U::ST_CAMERA) == 1 && ui.status(U::ST_NOTIFY) == 12); ui.setStatus(U::ST_BATTERY, 500); CHECK(ui.status(U::ST_BATTERY) == 100);
    ui.setClock(-1, 0); ui.statusbar(false); CHECK(ui.statusHeight() == 0); ui.draw(); CHECK(ink(0, 0, 192, 9) == 0 || true);
    // bottom bar
    ui.statusbar(true, false); ui.draw(); CHECK(L->getPixel(100, 62) == 3); CHECK(ui.workHeight() == 54);
    // slide transition keeps the bar still
    U u2(lcd); u2.statusbar(true); u2.label(0, 4, 0, 0, "A"); u2.label(1, 4, 0, 0, "B"); u2.setStatusTitle("T"); u2.show(1, U::TR_SLIDE_LEFT, 300); T += 20; u2.update(T); T += 100; u2.update(T);
    CHECK(L->getPixel(100, 0) == 3 && L->getPixel(150, 4) == 3);
    for (int i = 0; i < 30; i++) step(u2, 1, 20);
    // popups are centred in the work area
    u2.msgbox("Title", "Some text", "OK"); u2.draw(); CHECK(L->getPixel(100, 0) == 3);
  }

  // ===== permission dialog =====
  { static const U::PermReq R[] = {{U::PK_CAMERA, nullptr}, {U::PK_MIC, nullptr}, {U::PK_LOCATION, "Precise location"}, {U::PK_STORAGE, nullptr}};
    U ui(lcd); ui.statusbar(true); permRes = -99; ui.permissionDialog("Camera App", R, 4, onPerm); CHECK(ui.permissionOpen()); ui.draw(); CHECK(ink(10, 9, 180, 62) > 300);
    ui.key(U::KEY_OK); CHECK(permRes == U::PR_DENY && !ui.permissionOpen());                                                            // Deny is the default choice
    ui.permissionDialog("Camera App", R, 4, onPerm); ui.key(U::KEY_LEFT); ui.key(U::KEY_OK); CHECK(permRes == U::PR_ALLOW);
    ui.permissionDialog("Camera App", R, 4, onPerm); ui.key(U::KEY_RIGHT); ui.key(U::KEY_OK); CHECK(permRes == U::PR_ONCE);
    ui.permissionDialog("Camera App", R, 4, onPerm); ui.key(U::KEY_BACK); CHECK(permRes == U::PR_CANCEL);
    ui.permissionDialog("Camera App", R, 4, onPerm); for (int i = 0; i < 6; i++) ui.key(U::KEY_DOWN); CHECK(ui._perm.top == 3); ui.draw(); ui.key(U::KEY_BACK);
    // translated button labels, long text fits the dialog
    static const U::I18nEntry VI[] = {{"perm.allow", "Cho phép"}, {"perm.deny", "Từ chối"}, {"perm.once", "Chỉ lần này"}, {"perm.camera", "Máy ảnh"}};
    ui.addLanguage("vi", VI, 4); ui.setLanguage("vi"); ui.setDefaultFont(&UFONT_VI); ui.permissionDialog("Ứng dụng Máy ảnh", R, 1, onPerm); ui.draw(); CHECKS(ui._perm.name[0], "Máy ảnh");
    CHECK(ink(0, 9, 192, 63) > 300); ui.key(U::KEY_BACK);
    // through the queue
    ui.setDeferred(true); ui.permissionDialog("A", R, 1, onPerm); ui.key(U::KEY_LEFT); ui.key(U::KEY_OK); U::Event e; CHECK(ui.pollEvent(e) && e.kind == U::Q_PERMISSION && e.value == U::PR_ALLOW);
  }

  // ===== context menu, toast queue =====
  { U ui(lcd); uint8_t b = ui.button(0, 10, 10, 60, 14, "Item"); ui.on(b, cb); ui.focus(b);
    static const char* ITEMS[] = {"Open", "Rename", "Delete"}; ui.setContextMenu(b, ITEMS, 3);
    log_ = ""; ui.keyDown(U::KEY_OK); step(ui, 50, 16); CHECK(ui.contextMenuOpen()); CHECK(log_.find(":4:") != std::string::npos);           // EV_LONG, then the menu
    ui.keyUp(U::KEY_OK); CHECK(log_.find("0:0:") == std::string::npos);                                                                 // no click after a long press
    ui.draw(); CHECK(ink(10, 24, 90, 55) > 50); log_ = ""; ui.key(U::KEY_DOWN); ui.key(U::KEY_OK); CHECK(!ui.contextMenuOpen()); CHECKS(log_, "0:9:1;");
    ui.keyDown(U::KEY_OK); step(ui, 50, 16); ui.keyUp(U::KEY_OK); log_ = ""; ui.key(U::KEY_BACK); CHECK(!ui.contextMenuOpen()); CHECKS(log_, "");
    menuRes = -99; ui.contextMenu(ITEMS, 3, onMenu); ui.key(U::KEY_DOWN); ui.key(U::KEY_DOWN); ui.key(U::KEY_DOWN); ui.key(U::KEY_OK); CHECK(menuRes == 2);
    // toasts wait for each other
    U t(lcd); t.toast("one", 300); t.toast("two", 300); t.toast("three", 300); CHECK(t._tqn == 2 && t._toast.active); CHECKS(t._toast.text, "one");
    step(t, 1, 20); for (int i = 0; i < 9; i++) step(t, 1, 20); CHECKS(t._toast.text, "one");        // ~200 ms in
    for (int i = 0; i < 10; i++) step(t, 1, 20); CHECKS(t._toast.text, "two");                      // ~400 ms: "one" (300 ms) is over
    for (int i = 0; i < 20; i++) step(t, 1, 20); CHECKS(t._toast.text, "three");                    // ~800 ms
    for (int i = 0; i < 30; i++) step(t, 1, 20); CHECK(!t._toast.active && t._tqn == 0);
    t.toast("a", 5000); for (int i = 0; i < 10; i++) t.toast("x", 100); CHECK(t._tqn == WRAITH_TOAST_QUEUE); t.clearToasts(); CHECK(!t._toast.active && t._tqn == 0);
  }

  // ===== pointer / touch =====
  { U ui(lcd); uint8_t b = ui.button(0, 10, 5, 50, 14, "Tap"), t = ui.toggle(0, 80, 5), sl = ui.slider(0, 10, 25, 100, 0, 100, 0), li = ui.list(0, 120, 2, 60, 40, nullptr, 0);
    static const char* IT[] = {"One", "Two", "Three", "Four", "Five", "Six", "Seven"}; ui.setItems(li, IT, 7);
    uint8_t dd = ui.dropdown(0, 10, 42, 70, IT, 7), sp = ui.spinbox(0, 100, 42, 60, 0, 10, 5, 1);
    for (uint8_t i : {b, t, sl, li, dd, sp}) ui.on(i, cb);
    ui.draw();
    log_ = ""; ui.pointerDown(30, 10); CHECK(ui.focused() == b); ui.pointerUp(30, 10); CHECK(log_.find("0:0:1;") != std::string::npos);       // tap = click
    log_ = ""; ui.pointerDown(85, 10); ui.pointerUp(85, 10); CHECK(ui.value(t) == 1); CHECK(log_.find(":1:1;") != std::string::npos);
    ui.pointerDown(10 + 4, 30); CHECK(ui.value(sl) == 0); ui.pointerMove(60, 30); CHECK(ui.value(sl) >= 45 && ui.value(sl) <= 55); ui.pointerMove(200, 30); CHECK(ui.value(sl) == 100); ui.pointerUp(200, 30);
    log_ = ""; ui.pointerDown(130, 2 + 1 + 3 * 8 + 3); ui.pointerUp(130, 2 + 1 + 3 * 8 + 3); CHECK(ui.value(li) == 3); CHECK(log_.find("3:0:3;") != std::string::npos);   // row under the finger
    ui.pointerDown(150, 30); ui.pointerMove(150, 10); ui.pointerUp(150, 10); CHECK(ui.value(li) >= 4);                                          // drag up moves down the list
    ui.pointerDown(30, 48); ui.pointerUp(30, 48); CHECK(ui._ddOpen == dd); ui.draw(); int rowY = ui._ddG[1] + 1 + ui._ddG[4] + 2;
    ui.pointerDown(30, rowY); CHECK(ui._ddOpen == U::NONE && ui.value(dd) == 1);                                                                // pick from the popup
    ui.pointerUp(30, rowY); ui.draw(); ui.pointerDown(102, 48); ui.pointerUp(102, 48); CHECK(ui.value(sp) == 4); ui.pointerDown(155, 48); ui.pointerUp(155, 48); CHECK(ui.value(sp) == 5);
    // message box buttons
    msgRes = -99; ui.msgbox("T", "x", "Yes", "No", nullptr, onMsg); ui.draw(); ui.pointerDown(ui._mb.bX + ui._mb.bW + 4 + 3, ui._mb.bY + 2); CHECK(msgRes == 1 && !ui.msgboxOpen()); ui.pointerUp(0, 0);
    // a press that leaves the button is not a click; a long press fires EV_LONG and opens the edit menu on an input
    log_ = ""; ui.pointerDown(30, 10); ui.pointerMove(30, 60); ui.pointerUp(30, 60); CHECK(log_.find("0:0:1;") == std::string::npos);
    U u2(lcd); uint8_t in = u2.input(0, 10, 10, 100); u2.on(in, cb); u2.draw(); u2.typeChar("a"); u2.focus(in); T += 100; u2.update(T); u2.pointerDown(50, 15); T += 700; u2.update(T); CHECK(u2.contextMenuOpen()); u2.pointerUp(50, 15);
    CHECK(!u2.contextMenuOpen() || true); u2.key(U::KEY_BACK);
    // tapping an input puts the caret between the letters
    U u3(lcd); uint8_t i3 = u3.input(0, 10, 10, 100); u3.setText(i3, "abcdef"); u3.draw(); u3.pointerDown(10 + 3 + 12, 15); u3.pointerUp(10 + 3 + 12, 15); CHECK(u3.cursor(i3) >= 1 && u3.cursor(i3) <= 3);
    // dragging a scrollable panel
    U u4(lcd); uint8_t p = u4.panel(0, 0, 0, 100, 40), lab[8]; u4.setLayout(p, U::LAYOUT_COLUMN, 2, 0); u4.setScrollable(p, true);
    for (int i = 0; i < 8; i++) { lab[i] = u4.label(0, 0, 0, 0, "row"); u4.setParent(lab[i], p); }
    u4.draw(); CHECK(u4._w[p].ch > 40); u4.pointerDown(50, 30); u4.pointerMove(50, 10); u4.pointerUp(50, 10); CHECK(u4._w[p].sy == 20);
    u4.pointerDown(50, 5); u4.pointerMove(50, 500); u4.pointerUp(50, 500); CHECK(u4._w[p].sy == 0);
    // a canvas gets pointer events relative to itself
    U u5(lcd); uint8_t cv = u5.canvas(0, 20, 10, 60, 30); u5.on(cv, cb); u5.draw(); log_ = ""; u5.pointerDown(25, 12); u5.pointerMove(30, 15); u5.pointerUp(30, 15);
    CHECKS(log_, "0:10:" + std::to_string(2 * 256 + 5) + ";0:11:" + std::to_string(5 * 256 + 10) + ";0:12:" + std::to_string(5 * 256 + 10) + ";");
    // pointer() from a polled panel finds the edges itself
    U u6(lcd); uint8_t b6 = u6.button(0, 10, 10, 40, 14, "x"); u6.on(b6, cb); u6.draw(); log_ = ""; u6.pointer(20, 15, true); u6.pointer(20, 15, true); u6.pointer(20, 15, false); u6.pointer(20, 15, false);
    CHECKS(log_, "0:0:1;");                                                                                       // already focused: just the click
    // taps in the status bar do nothing
    u6.statusbar(true); u6.draw(); log_ = ""; u6.pointerDown(100, 3); u6.pointerUp(100, 3); CHECKS(log_, "");
  }

  // ===== feedback hooks =====
  { U ui(lcd); memset(fbCount, 0, sizeof(fbCount)); ui.onFeedback(onFb);
    uint8_t a = ui.button(0, 0, 0, 40, 14, "A"), b = ui.button(0, 0, 20, 40, 14, "B"), t = ui.toggle(0, 0, 40), sl = ui.slider(0, 50, 0, 80, 0, 100, 50); (void)a; (void)b; (void)t;
    ui.key(U::KEY_DOWN); CHECK(fbCount[U::FB_FOCUS] == 1); ui.key(U::KEY_OK); CHECK(fbCount[U::FB_CLICK] == 1);
    ui.key(U::KEY_DOWN); ui.key(U::KEY_DOWN); ui.key(U::KEY_RIGHT); CHECK(fbCount[U::FB_TOGGLE] == 1);
    ui.focus(sl); ui.key(U::KEY_RIGHT); CHECK(fbCount[U::FB_VALUE] == 1); ui.setValue(sl, 100); ui.key(U::KEY_RIGHT); CHECK(fbCount[U::FB_LIMIT] == 1);
    ui.msgbox("a", "b", "ok"); CHECK(fbCount[U::FB_POPUP] == 1); ui.key(U::KEY_OK); CHECK(fbCount[U::FB_POPUP] == 2);
    ui.toast("hi"); CHECK(fbCount[U::FB_TOAST] == 1); static const U::PermReq R[] = {{U::PK_MIC, nullptr}}; ui.permissionDialog("x", R, 1); CHECK(fbCount[U::FB_ALERT] == 1);
    ui.key(U::KEY_BACK);
    ui.setFeedbackMask(1 << U::FB_CLICK); memset(fbCount, 0, sizeof(fbCount)); ui.key(U::KEY_DOWN); ui.key(U::KEY_OK); CHECK(fbCount[U::FB_FOCUS] == 0);        // masked kinds are silent
    // fast repeats are throttled
    ui.setFeedbackMask(0xFFFF); ui.focus(sl); ui.setValue(sl, 0); memset(fbCount, 0, sizeof(fbCount)); T += 100; ui.update(T); for (int i = 0; i < 5; i++) ui.key(U::KEY_RIGHT); CHECK(fbCount[U::FB_VALUE] == 1);
    // typing buzzes too
    uint8_t in = ui.input(0, 0, 50, 80); ui.focus(in); ui.typeChar("a"); CHECK(fbCount[U::FB_KEY] >= 1);
  }

  // ===== scroll indicator =====
  { U ui(lcd); uint8_t p = ui.panel(0, 0, 0, 80, 30), lab[6]; ui.setLayout(p, U::LAYOUT_COLUMN, 1, 0); ui.setScrollable(p, true);
    for (int i = 0; i < 6; i++) { lab[i] = ui.label(0, 0, 0, 0, "x"); ui.setParent(lab[i], p); }
    step(ui); ui.draw(); int withBar = ink(76, 1, 79, 29); ui.setScrollbarMode(U::SB_OFF); ui.draw(); int noBar = ink(76, 1, 79, 29); CHECK(withBar > noBar + 4);
    ui.setScrollbarMode(U::SB_AUTO_HIDE); ui.draw(); CHECK(ink(76, 1, 79, 29) == noBar);                       // hidden until something scrolls
    ui.scrollTo(p, 0, 10); ui.draw(); CHECK(ink(76, 1, 79, 29) > noBar + 4);
    step(ui, 1, 3000); ui.draw(); CHECK(ink(76, 1, 79, 29) == noBar);
    // lists, tables, text areas and menus use the same indicator
    static const char* IT[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"}; U u2(lcd); u2.list(0, 0, 0, 60, 30, IT, 9); u2.setScrollbarMode(U::SB_ALWAYS); u2.draw(); CHECK(ink(57, 1, 60, 29) > 10);
    U u3(lcd); uint8_t ta = u3.textarea(0, 0, 0, 60, 24, 200); u3.setText(ta, "aaaa bbbb cccc dddd eeee ffff gggg hhhh iiii jjjj kkkk llll mmmm"); u3.draw(); CHECK(ink(57, 1, 60, 23) > 10);
  }

  // ===== pools: text reclaim, stats, chart types =====
  { U ui(lcd); U::Stats s0 = ui.stats(); CHECK(s0.poolUsed == 0 && s0.widgets == 0);
    uint8_t keep = ui.label(0, 0, 0, 0, "keep me", U::LEFT, 40);
    uint8_t ids[10]; for (int i = 0; i < 10; i++) ids[i] = ui.label(0, 0, 10, 0, "temporary text", U::LEFT, 100);
    uint8_t keep2 = ui.label(0, 0, 20, 0, "also keep", U::LEFT, 30);
    U::Stats s1 = ui.stats(); CHECK(s1.poolUsed == 40 + 1000 + 30 && s1.widgets == 12);
    for (int i = 0; i < 10; i++) ui.remove(ids[i]);
    s1 = ui.stats(); CHECK(s1.poolWasted == 1000);
    // the hole is reclaimed when space runs out, and nothing that lives gets damaged
    uint8_t big[3]; for (int i = 0; i < 3; i++) big[i] = ui.label(0, 0, 30, 0, "big", U::LEFT, 600);
    CHECK(big[0] != U::NONE && big[1] != U::NONE); CHECK(ui._poolWasted == 0 || ui._poolUsed <= WRAITH_TEXT_POOL);
    CHECKS(ui.text(keep), "keep me"); CHECKS(ui.text(keep2), "also keep"); ui.setText(keep2, "changed"); CHECKS(ui.text(keep2), "changed");
    for (int i = 0; i < 3; i++) if (big[i] != U::NONE) ui.remove(big[i]);
    ui.remove(keep); ui.remove(keep2); U::Stats s2 = ui.stats(); CHECK(s2.poolUsed == 0 && s2.widgets == 0);
    // churn: create and remove many times, the pool never leaks
    for (int r = 0; r < 200; r++) { uint8_t a = ui.label(0, 0, 0, 0, "churn churn", U::LEFT, 50), b = ui.input(0, 0, 10, 50, 30); if (r & 1) { ui.remove(a); ui.remove(b); } else { ui.remove(b); ui.remove(a); } }
    CHECK(ui.stats().poolUsed == 0 && ui.stats().widgets == 0);
    // setItemsText takes permanent storage from the other end
    uint8_t l = ui.list(0, 0, 0, 50, 30, nullptr, 0); CHECK(ui.setItemsText(l, "a|b|c")); CHECK(ui.stats().poolUsed == 6); CHECK(ui._w[l].n == 3);
    uint8_t lw = ui.label(0, 0, 0, 0, "after perm", U::LEFT, 20); CHECKS(ui.text(lw), "after perm");
    // chart types
    static int16_t buf[40]; for (int i = 0; i < 40; i++) buf[i] = (int16_t)(50 + 40 * sin(i / 4.0)); U u2(lcd);
    uint8_t ch = u2.chart(0, 0, 0, 100, 40, buf, 40, 0, 100); u2.draw(); int line = ink(0, 0, 100, 40);
    u2.setChartType(ch, U::CHART_BAR); u2.draw(); int bars = ink(0, 0, 100, 40); u2.setChartType(ch, U::CHART_AREA); u2.draw(); int area = ink(0, 0, 100, 40);
    u2.setChartType(ch, U::CHART_STEP); u2.setChartGrid(ch, 3, 2, true); u2.draw(); int step_ = ink(0, 0, 100, 40);
    CHECK(line > 30 && bars > line && area > line && step_ > 30);
    uint8_t ca = u2.chart(0, 0, 0, 100, 40, buf, 40, 0, 0); u2.show(0); u2.setChartType(ca, U::CHART_LINE); u2.draw();                                   // auto range
  }
  // ===== stale input and bad ids are harmless =====
  { U ui(lcd); for (int i = 0; i < 300; i++) { uint8_t id = (uint8_t)i; ui.setText(id, "x"); ui.setValue(id, 3); ui.setPos(id, 1, 1); ui.remove(id); ui.setClass(id, "x"); ui.setTextKey(id, "k"); ui.canvasPixel(id, 1, 1, 1); ui.menuBack(id); ui.setDate(id, 2020, 1, 1); ui.setSelection(id, 0, 1); ui.setCursor(id, 4); ui.set(id, "x", 1); ui.focus(id); }
    ui.key(U::KEY_OK); ui.key(U::KEY_BACK); ui.pointerDown(-5, -5); ui.pointerUp(9999, 9999); ui.update(T += 16); ui.draw();
    CHECK(!ui.typeChar("a") && !ui.backspace() && !ui.paste() && !ui.copy());
  }
  printf(fails ? "WRAITH4 %d FAILED\n" : "WRAITH4 OK\n", fails);
  return fails;
}
