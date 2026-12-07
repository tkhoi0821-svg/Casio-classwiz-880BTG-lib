// WraithUI 3: languages, theme files, classes, building from descriptions, status bar, permission dialog,
// context menu and pointer / touch input.
#include "WraithUI.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

static inline int16_t imin(int16_t a, int16_t b) { return a < b ? a : b; }
static inline int16_t imax(int16_t a, int16_t b) { return a > b ? a : b; }
static void cpy(char* d, size_t cap, const char* s) {
  size_t n = strlen(s);
  if (n >= cap) { n = cap - 1; while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }
  memcpy(d, s, n); d[n] = 0;
}
bool WraithUI::fail(const char* msg, const char* detail) {
  if (detail) snprintf(_err, sizeof(_err), "%s '%s'", msg, detail); else snprintf(_err, sizeof(_err), "%s", msg);
  return false;
}

// ================= languages =================
int WraithUI::langIndex(const char* code) const {
  if (!code) return -1;
  for (uint8_t i = 0; i < WRAITH_I18N_LANGS; i++) if (_lang[i].used && !strcmp(_lang[i].code, code)) return i;
  return -1;
}
bool WraithUI::addLanguage(const char* code, const I18nEntry* table, uint16_t n) {
  if (!code || !*code) return fail("empty language code");
  int i = langIndex(code);
  if (i < 0) { for (uint8_t k = 0; k < WRAITH_I18N_LANGS; k++) if (!_lang[k].used) { i = k; break; } }
  if (i < 0) return fail("too many languages");
  cpy(_lang[i].code, sizeof(_lang[i].code), code); _lang[i].tbl = table; _lang[i].n = n; _lang[i].used = true;
  if (_curLang == 0xFF) _curLang = (uint8_t)i;
  if (_fbLang == 0xFF) _fbLang = (uint8_t)i;
  return true;
}
const char* WraithUI::lookup(const char* key, uint8_t lang) const {
  if (lang >= WRAITH_I18N_LANGS || !_lang[lang].used) return nullptr;
#if WRAITH_I18N_POOL > 0
  for (int i = (int)_nDyn - 1; i >= 0; i--) if (_dyn[i].lang == lang && !strcmp(_dyn[i].key, key)) return _dyn[i].text;
#endif
  const Lang& L = _lang[lang];
  for (uint16_t i = 0; i < L.n; i++) if (!strcmp(L.tbl[i].key, key)) return L.tbl[i].text;
  return nullptr;
}
const char* WraithUI::tOr(const char* key, const char* dflt) const {
  if (!key) return dflt;
  if (key[0] == '@') key++;
  const char* s = lookup(key, _curLang);
  if (!s && _fbLang != _curLang) s = lookup(key, _fbLang);
  return s ? s : dflt;
}
const char* WraithUI::t(const char* key) const {
  if (!key) return "";
  if (key[0] == '@') key++;
  return tOr(key, key);
}
const char* WraithUI::language() const { return _curLang < WRAITH_I18N_LANGS && _lang[_curLang].used ? _lang[_curLang].code : ""; }
uint16_t WraithUI::maxTrLen(const char* key) const {
  uint16_t m = 0;
  for (uint8_t i = 0; i < WRAITH_I18N_LANGS; i++) { const char* s = lookup(key, i); if (s && strlen(s) > m) m = (uint16_t)strlen(s); }
  return m;
}
bool WraithUI::setLanguage(const char* code) {
  int i = langIndex(code);
  if (i < 0) return fail("unknown language", code ? code : "");
  _curLang = (uint8_t)i;
  for (uint8_t k = 0; k < WRAITH_MAX_WIDGETS; k++) if (_w[k].type != T_FREE && (_w[k].f2 & F2_KEY)) refreshKeyText(k);
  _dirty = _layoutDirty = true;
  return true;
}
void WraithUI::setFallbackLanguage(const char* code) { int i = langIndex(code); if (i >= 0) _fbLang = (uint8_t)i; }
void WraithUI::clearLoadedLanguages() {
#if WRAITH_I18N_POOL > 0
  _nDyn = 0; _i18nUsed = 0;
  for (uint8_t i = 0; i < WRAITH_I18N_LANGS; i++) if (_lang[i].used && !_lang[i].tbl) { _lang[i].used = false; if (_curLang == i) _curLang = 0xFF; if (_fbLang == i) _fbLang = 0xFF; }
#endif
}

// "key = value" lines with "[section]" headers and '#' comments. The callback sees one pair at a time.
bool WraithUI::parseIni(const char* text, size_t len, bool (WraithUI::*line)(const char*, const char*, const char*, void*), void* ctx) {
  if (!text) return fail("no text");
  if (!len) len = strlen(text);
  char section[24] = {0}; int lineNo = 0; size_t p = 0;
  while (p < len) {
    size_t e = p; while (e < len && text[e] != '\n') e++;
    lineNo++;
    const char* s = text + p; size_t n = e - p; p = e + 1;
    while (n && (s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
    while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
    if (!n || *s == '#' || *s == ';') continue;
    char msg[40];
    if (*s == '[') {
      if (s[n - 1] != ']' || n < 3 || n - 2 >= sizeof(section)) { snprintf(msg, sizeof(msg), "bad section, line %d", lineNo); return fail(msg); }
      memcpy(section, s + 1, n - 2); section[n - 2] = 0; continue;
    }
    const char* eq = (const char*)memchr(s, '=', n);
    if (!eq) { snprintf(msg, sizeof(msg), "missing '=', line %d", lineNo); return fail(msg); }
    char key[32], val[200]; size_t kl = (size_t)(eq - s), vl = n - kl - 1;
    while (kl && (s[kl - 1] == ' ' || s[kl - 1] == '\t')) kl--;
    const char* v = eq + 1; while (vl && (*v == ' ' || *v == '\t')) { v++; vl--; }
    if (vl >= 2 && v[0] == '"' && v[vl - 1] == '"') { v++; vl -= 2; }
    if (!kl || kl >= sizeof(key) || vl >= sizeof(val)) { snprintf(msg, sizeof(msg), "bad key or value, line %d", lineNo); return fail(msg); }
    memcpy(key, s, kl); key[kl] = 0; memcpy(val, v, vl); val[vl] = 0;
    if (!(this->*line)(section, key, val, ctx)) { snprintf(msg, sizeof(msg), "line %d: %.20s", lineNo, _err); return fail(msg); }
  }
  return true;
}
bool WraithUI::langLine(const char*, const char* key, const char* value, void* ctx) {
#if WRAITH_I18N_POOL > 0
  uint8_t lang = (uint8_t)(uintptr_t)ctx;
  char buf[200]; size_t o = 0;
  for (const char* c = value; *c && o < sizeof(buf) - 1; c++) {            // \n and \\ inside values
    if (*c == '\\' && c[1] == 'n') { buf[o++] = '\n'; c++; } else if (*c == '\\' && c[1] == '\\') { buf[o++] = '\\'; c++; } else buf[o++] = *c;
  }
  buf[o] = 0;
  size_t kl = strlen(key) + 1, vl = o + 1;
  if (_nDyn >= WRAITH_I18N_MAX) return fail("too many entries");
  if (_i18nUsed + kl + vl > WRAITH_I18N_POOL) return fail("language pool full");
  char* k = _i18nPool + _i18nUsed; memcpy(k, key, kl); _i18nUsed += (uint16_t)kl;
  char* v = _i18nPool + _i18nUsed; memcpy(v, buf, vl); _i18nUsed += (uint16_t)vl;
  _dyn[_nDyn].key = k; _dyn[_nDyn].text = v; _dyn[_nDyn].lang = lang; _nDyn++;
  return true;
#else
  (void)key; (void)value; (void)ctx; return fail("no runtime language pool");
#endif
}
bool WraithUI::loadLanguage(const char* code, const char* text, size_t len) {
#if WRAITH_I18N_POOL > 0
  if (!code || !*code) return fail("empty language code");
  int i = langIndex(code);
  if (i < 0) {
    for (uint8_t k = 0; k < WRAITH_I18N_LANGS; k++) if (!_lang[k].used) { i = k; break; }
    if (i < 0) return fail("too many languages");
    cpy(_lang[i].code, sizeof(_lang[i].code), code); _lang[i].tbl = nullptr; _lang[i].n = 0; _lang[i].used = true;
    if (_curLang == 0xFF) _curLang = (uint8_t)i;
    if (_fbLang == 0xFF) _fbLang = (uint8_t)i;
  }
  bool ok = parseIni(text, len, &WraithUI::langLine, (void*)(uintptr_t)i);
  if ((uint8_t)i == _curLang) setLanguage(code);
  return ok;
#else
  (void)code; (void)text; (void)len; return fail("no runtime language pool");
#endif
}

// ================= classes, fonts, theme files =================
bool WraithUI::registerFont(const char* name, const UFont* f) {
  if (!name || !*name || !f || strlen(name) >= sizeof(_fonts[0].name)) return fail("bad font name");
  for (uint8_t i = 0; i < _nFonts; i++) if (!strcmp(_fonts[i].name, name)) { _fonts[i].f = f; return true; }
  if (_nFonts >= WRAITH_MAX_FONTS) return fail("too many fonts");
  cpy(_fonts[_nFonts].name, sizeof(_fonts[0].name), name); _fonts[_nFonts].f = f; _nFonts++;
  return true;
}
const UFont* WraithUI::fontByName(const char* name) const {
  for (uint8_t i = 0; i < _nFonts; i++) if (!strcmp(_fonts[i].name, name)) return _fonts[i].f;
  return nullptr;
}
WraithUI::Cls* WraithUI::classRef(const char* name, bool create) {
  for (uint8_t i = 0; i < _nCls; i++) if (!strcmp(_cls[i].name, name)) return &_cls[i];
  if (!create || _nCls >= WRAITH_MAX_CLASSES || !*name || strlen(name) >= sizeof(_cls[0].name)) return nullptr;
  Cls& c = _cls[_nCls++]; cpy(c.name, sizeof(c.name), name); c.st = Style();
  return &c;
}
bool WraithUI::defineClass(const char* name, const Style& s) {
  Cls* c = classRef(name ? name : "", true);
  if (!c) return fail("cannot define class", name ? name : "");
  c->st = s; _dirty = _layoutDirty = true;
  return true;
}
bool WraithUI::parseColor(const char* s, int8_t* out) {
  static const struct { const char* n; int8_t v; } N[] = {{"white", 0}, {"light", 1}, {"lightgray", 1}, {"dark", 2}, {"darkgray", 2}, {"gray", 2}, {"black", 3}, {"transparent", 4}};
  for (size_t i = 0; i < sizeof(N) / sizeof(N[0]); i++) if (!strcmp(s, N[i].n)) { *out = N[i].v; return true; }
  char* end; long v = strtol(s, &end, 10);
  if (end == s || *end || v < 0 || v > 4) return fail("color must be 0..3 or a name", s);
  *out = (int8_t)v; return true;
}
bool WraithUI::themeLine(const char* section, const char* key, const char* value, void*) {
  int8_t v;
  if (!strcmp(section, "theme")) {
    if (!strcmp(key, "base")) {
      Theme t = !strcmp(value, "light") ? THEME_LIGHT : !strcmp(value, "dark") ? THEME_DARK : !strcmp(value, "gray") ? THEME_GRAY : !strcmp(value, "haunted") ? THEME_HAUNTED : THEME_CUSTOM;
      if (t == THEME_CUSTOM) return fail("unknown base theme", value);
      setTheme(t); _theme = THEME_CUSTOM; return true;
    }
    if (!strcmp(key, "radius")) { char* end; long r = strtol(value, &end, 10); if (end == value || *end || r < 0 || r > 8) return fail("radius must be 0..8"); _c.radius = (uint8_t)r; _theme = THEME_CUSTOM; return true; }
    uint8_t* slot = !strcmp(key, "bg") ? &_c.bg : !strcmp(key, "fg") ? &_c.fg : !strcmp(key, "track") ? &_c.track : !strcmp(key, "accent") ? &_c.accent :
                    !strcmp(key, "panel") ? &_c.panel : !strcmp(key, "border") ? &_c.border : !strcmp(key, "focus_bg") ? &_c.fbg : !strcmp(key, "focus_fg") ? &_c.ffg :
                    !strcmp(key, "disabled") ? &_c.dis : nullptr;
    if (!slot) return fail("unknown theme key", key);
    if (!parseColor(value, &v)) return false;
    *slot = (uint8_t)v; _theme = THEME_CUSTOM; return true;
  }
  const char* cname = section[0] == '.' ? section + 1 : (!strncmp(section, "class ", 6) ? section + 6 : nullptr);
  if (!cname) return fail("unknown section", section);
  bool existed = classRef(cname, false) != nullptr;
  Cls* c = classRef(cname, true);
  if (!c) return fail("cannot define class", cname);
  bool ok = true;
  if (!strcmp(key, "font")) { const UFont* f = fontByName(value); if (!f) ok = fail("unknown font", value); else c->st.font = f; }
  else if (!strcmp(key, "fg") || !strcmp(key, "bg") || !strcmp(key, "border_color")) {
    if (!parseColor(value, &v)) ok = false;
    else if (key[0] == 'f') c->st.fg = v; else if (key[0] == 'b' && key[1] == 'g') c->st.bg = v; else c->st.borderColor = v;
  } else {
    char* end; long n = strtol(value, &end, 10);
    if (end == value || *end || n < 0 || n > 20) ok = fail("number expected for", key);
    else if (!strcmp(key, "border")) c->st.border = (int8_t)n; else if (!strcmp(key, "radius")) c->st.radius = (int8_t)n; else if (!strcmp(key, "pad")) c->st.pad = (int8_t)n;
    else ok = fail("unknown class key", key);
  }
  if (!ok && !existed) _nCls--;                                              // a failed line does not leave an empty class behind
  return ok;
}
bool WraithUI::loadTheme(const char* text, size_t len) {
  bool ok = parseIni(text, len, &WraithUI::themeLine, nullptr);
  _dirty = _layoutDirty = true;
  return ok;
}
bool WraithUI::loadTheme(Stream& s) {
  char buf[1025]; size_t n = 0;
  while (s.available() && n < 1024) { size_t want = (size_t)s.available(); if (want > 1024 - n) want = 1024 - n; int r = s.readBytes(buf + n, want); if (r <= 0) break; n += (size_t)r; }
  buf[n] = 0;
  if (s.available()) return fail("theme file longer than 1 KB");
  return loadTheme(buf, n);
}

// ================= create / set / build =================
#define M(t) (1u << (t))
static const uint32_t MASK_TEXT = M(1) | M(2) | M(6) | M(11) | M(12);        // label button checkbox textarea input (T_ numbers)
uint8_t WraithUI::create(const char* type, uint8_t parent, uint8_t screen) {
  if (!type || !*type) { fail("no widget type"); return NONE; }
  if (parent != NONE && !(alive(parent) && isContainer(_w[parent]))) { fail("parent is not a container"); return NONE; }
  uint8_t s = screen == 0xFE ? (parent != NONE ? _w[parent].screen : 0) : screen;
  uint8_t id = NONE; Layout lay = LAYOUT_NONE; uint8_t cols = 0;
  if (!strcmp(type, "panel")) id = panel(s, 0, 0, 0, 0);
  else if (!strcmp(type, "column")) { id = panel(s, 0, 0, 0, 0); lay = LAYOUT_COLUMN; }
  else if (!strcmp(type, "row")) { id = panel(s, 0, 0, 0, 0); lay = LAYOUT_ROW; }
  else if (!strcmp(type, "wrap")) { id = panel(s, 0, 0, 0, 0); lay = LAYOUT_ROW_WRAP; }
  else if (!strcmp(type, "grid")) { id = panel(s, 0, 0, 0, 0); lay = LAYOUT_GRID; cols = 2; }
  else if (!strcmp(type, "label")) id = label(s, 0, 0, 0, "");
  else if (!strcmp(type, "button")) id = button(s, 0, 0, 0, 0, "");
  else if (!strcmp(type, "bar")) id = bar(s, 0, 0, 60, 8);
  else if (!strcmp(type, "slider")) id = slider(s, 0, 0, 80, 0, 100, 0);
  else if (!strcmp(type, "toggle")) id = toggle(s, 0, 0);
  else if (!strcmp(type, "checkbox")) id = checkbox(s, 0, 0, 0, "");
  else if (!strcmp(type, "list")) id = list(s, 0, 0, 100, 40, nullptr, 0);
  else if (!strcmp(type, "gauge")) id = gauge(s, 0, 0, 24, 0, 100);
  else if (!strcmp(type, "textarea")) id = textarea(s, 0, 0, 100, 30);
  else if (!strcmp(type, "input")) id = input(s, 0, 0, 100);
  else if (!strcmp(type, "dropdown")) id = dropdown(s, 0, 0, 80, nullptr, 0);
  else if (!strcmp(type, "roller")) id = roller(s, 0, 0, 60, 30, nullptr, 0);
  else if (!strcmp(type, "spinbox")) id = spinbox(s, 0, 0, 60, 0, 100, 0);
  else if (!strcmp(type, "tabview")) id = tabview(s, 0, 0, 120, 50, nullptr, 0);
  else if (!strcmp(type, "arc")) id = arc(s, 0, 0, 30, 0, 100);
  else if (!strcmp(type, "meter")) id = meter(s, 0, 0, 60, 0, 100);
  else if (!strcmp(type, "led")) id = led(s, 0, 0, 8);
  else if (!strcmp(type, "spinner")) id = spinner(s, 0, 0, 12);
  else if (!strcmp(type, "keyboard")) id = keyboard(s, 0, 0, 192, 45);
  else if (!strcmp(type, "scale")) id = scale(s, 0, 0, 100, 16, 0, 100);
  else if (!strcmp(type, "calendar")) id = calendar(s, 0, 0, 140, 56, 2026, 1, 1);
  else if (!strcmp(type, "canvas")) id = canvas(s, 0, 0, 64, 32);
  else if (!strcmp(type, "image") || !strcmp(type, "table") || !strcmp(type, "chart") || !strcmp(type, "custom") || !strcmp(type, "menu") || !strcmp(type, "icongrid")) {
    fail("this widget needs pointers: create it with the C++ call", type); return NONE;
  } else { fail("unknown widget type", type); return NONE; }
  if (id == NONE) { fail("no free widget slot"); return NONE; }
  if (lay != LAYOUT_NONE) { if (lay == LAYOUT_GRID) setGrid(id, cols); else setLayout(id, lay); }
  if (parent != NONE) setParent(id, parent, _w[parent].type == T_TABVIEW ? 0 : NONE);
  return id;
}
static bool truthy(const char* s, bool* out) {
  if (!strcmp(s, "true") || !strcmp(s, "yes") || !strcmp(s, "on") || !strcmp(s, "1")) { *out = true; return true; }
  if (!strcmp(s, "false") || !strcmp(s, "no") || !strcmp(s, "off") || !strcmp(s, "0")) { *out = false; return true; }
  return false;
}
bool WraithUI::setProp(uint8_t id, const char* key, const char* sv, bool isNum, int32_t nv) {
  if (!alive(id)) return fail("no such widget");
  if (!key) return fail("no property name");
  W& w = _w[id]; uint8_t ty = w.type; char tmp[16];
  // numeric value: from nv, or parsed from the text
  bool numOK = isNum; int32_t n = nv;
  if (!isNum && sv) { char* end; long v = strtol(sv, &end, 10); if (end != sv && !*end) { numOK = true; n = v; } }
  bool bv = false, boolOK = false;
  if (isNum) { bv = nv != 0; boolOK = true; } else if (sv) boolOK = truthy(sv, &bv);
  auto notFor = [&]() { char m[48]; snprintf(m, sizeof(m), "'%s' is not for this widget", key); return fail(m); };
  auto needNum = [&]() { return fail("number expected for", key); };
  auto needStr = [&]() { return fail("text expected for", key); };
  auto needBool = [&]() { return fail("true/false expected for", key); };
  uint32_t tb = M(ty);
  if (!strcmp(key, "x") || !strcmp(key, "y")) { if (!numOK) return needNum(); if (key[0] == 'x') setPos(id, (int16_t)n, w.y); else setPos(id, w.x, (int16_t)n); return true; }
  if (!strcmp(key, "w")) { if (!numOK) return needNum(); setSize(id, (int16_t)n, (w.autosz & 2) ? 0 : w.h); return true; }
  if (!strcmp(key, "h")) { if (!numOK) return needNum(); setSize(id, (w.autosz & 1) ? 0 : w.w, (int16_t)n); return true; }
  if (!strcmp(key, "text")) {
    if (!(tb & MASK_TEXT)) return notFor();
    if (isNum) { snprintf(tmp, sizeof(tmp), "%ld", (long)nv); setText(id, tmp); } else if (sv) setText(id, sv); else return needStr();
    return true;
  }
  if (!strcmp(key, "name")) { if (isNum || !sv) return needStr(); setName(id, sv); return true; }
  if (!strcmp(key, "class")) { if (isNum || !sv) return needStr(); for (uint8_t i = 0; i < _nCls; i++) if (!strcmp(_cls[i].name, sv)) { w.cls = i + 1; _dirty = _layoutDirty = true; return true; } return fail("unknown class", sv); }
  if (!strcmp(key, "visible")) { if (!boolOK) return needBool(); setVisible(id, bv); return true; }
  if (!strcmp(key, "enabled")) { if (!boolOK) return needBool(); setEnabled(id, bv); return true; }
  if (!strcmp(key, "focus")) { if (!boolOK) return needBool(); if (bv) focus(id); return true; }
  if (!strcmp(key, "align")) {
    if (isNum || !sv) return needStr();
    if (!strcmp(sv, "left")) setAlign(id, LEFT); else if (!strcmp(sv, "center")) setAlign(id, CENTER); else if (!strcmp(sv, "right")) setAlign(id, RIGHT); else return fail("align is left, center or right", sv);
    return true;
  }
  if (!strcmp(key, "font")) { if (isNum || !sv) return needStr(); const UFont* f = fontByName(sv); if (!f) return fail("unknown font", sv); setFont(id, f); return true; }
  if (!strcmp(key, "grow")) { if (!numOK) return needNum(); setGrow(id, (uint8_t)imax(0, imin((int16_t)n, 255))); return true; }
  if (!strcmp(key, "span")) { if (!numOK) return needNum(); setSpan(id, (uint8_t)imax(1, imin((int16_t)n, 16))); return true; }
  if (!strcmp(key, "tab")) { if (!numOK) return needNum(); if (w.parent == NONE || _w[w.parent].type != T_TABVIEW) return fail("'tab' needs a tabview parent"); w.tab = (uint8_t)n; _dirty = _layoutDirty = true; return true; }
  if (!strcmp(key, "scroll") || !strcmp(key, "layout") || !strcmp(key, "gap") || !strcmp(key, "pad") || !strcmp(key, "cols")) {
    if (!isContainer(w)) return notFor();
    if (!strcmp(key, "scroll")) { if (!boolOK) return needBool(); setScrollable(id, bv); return true; }
    if (!strcmp(key, "layout")) {
      if (isNum || !sv) return needStr();
      Layout l = !strcmp(sv, "none") ? LAYOUT_NONE : !strcmp(sv, "column") ? LAYOUT_COLUMN : !strcmp(sv, "row") ? LAYOUT_ROW : !strcmp(sv, "wrap") ? LAYOUT_ROW_WRAP : !strcmp(sv, "grid") ? LAYOUT_GRID : (Layout)99;
      if (l == (Layout)99) return fail("layout is none, column, row, wrap or grid", sv);
      if (l == LAYOUT_GRID) setGrid(id, w.cols ? w.cols : 2, w.gap, w.pad); else setLayout(id, l, w.gap, w.pad);
      return true;
    }
    if (!numOK) return needNum();
    if (!strcmp(key, "gap")) setLayout(id, (Layout)w.layout, (uint8_t)n, w.pad);
    else if (!strcmp(key, "pad")) setLayout(id, (Layout)w.layout, w.gap, (uint8_t)n);
    else { w.cols = (uint8_t)imax(1, imin((int16_t)n, 16)); _dirty = _layoutDirty = true; }
    return true;
  }
  if (!strcmp(key, "value")) {
    if (!numOK) return needNum();
    if (tb & (M(T_LABEL) | M(T_BUTTON) | M(T_INPUT) | M(T_TEXTAREA) | M(T_PANEL) | M(T_IMAGE) | M(T_CUSTOM) | M(T_KEYBOARD) | M(T_SPINNER))) return notFor();
    setValue(id, (int16_t)n); return true;
  }
  if (!strcmp(key, "min") || !strcmp(key, "max") || !strcmp(key, "step")) {
    if (!(tb & (M(T_BAR) | M(T_SLIDER) | M(T_GAUGE) | M(T_SPINBOX) | M(T_ARC) | M(T_METER) | M(T_SCALE)))) return notFor();
    if (!numOK) return needNum();
    if (key[1] == 'i') setRange(id, (int16_t)n, w.mx); else if (key[1] == 'a') setRange(id, w.mn, (int16_t)n); else setRange(id, w.mn, w.mx, (int16_t)n);
    return true;
  }
  if (!strcmp(key, "vertical")) { if (!(tb & (M(T_BAR) | M(T_SLIDER) | M(T_SCALE)))) return notFor(); if (!boolOK) return needBool(); setVertical(id, bv); return true; }
  if (!strcmp(key, "long")) {
    if (ty != T_LABEL) return notFor();
    if (isNum || !sv) return needStr();
    LongMode m = !strcmp(sv, "clip") ? LONG_CLIP : !strcmp(sv, "dots") ? LONG_DOTS : !strcmp(sv, "wrap") ? LONG_WRAP : !strcmp(sv, "scroll") ? LONG_SCROLL : (LongMode)99;
    if (m == (LongMode)99) return fail("long is clip, dots, wrap or scroll", sv);
    setLongMode(id, m); return true;
  }
  if (!strcmp(key, "items")) {
    if (!(tb & (M(T_LIST) | M(T_DROPDOWN) | M(T_ROLLER) | M(T_TABVIEW)))) return notFor();
    if (isNum || !sv) return needStr();
    return setItemsText(id, sv);
  }
  if (!strcmp(key, "telex")) { if (!(tb & (M(T_INPUT) | M(T_TEXTAREA)))) return notFor(); if (!boolOK) return needBool(); setTelex(id, bv); return true; }
  if (!strcmp(key, "editable")) { if (ty != T_TEXTAREA) return notFor(); if (!boolOK) return needBool(); setEditable(id, bv); return true; }
  return fail("unknown property", key);
}
bool WraithUI::set(uint8_t id, const char* key, const char* value) { return setProp(id, key, value, false, 0); }
bool WraithUI::set(uint8_t id, const char* key, int32_t value) { return setProp(id, key, nullptr, true, value); }

uint8_t WraithUI::build(const UiNode& node, uint8_t parent, uint8_t screen) {
  uint8_t id = create(node.type, parent, screen);
  if (id == NONE) return NONE;
  const char* p = node.attrs ? node.attrs : "";
  while (*p) {                                                             // key=value key="value with spaces" ...
    while (*p == ' ' || *p == '\t' || *p == '\n') p++;
    if (!*p) break;
    char key[20], val[100]; size_t kn = 0, vn = 0;
    while (*p && *p != '=' && *p != ' ' && kn < sizeof(key) - 1) key[kn++] = *p++;
    key[kn] = 0;
    if (*p != '=') { fail("expected key=value near", key); return NONE; }
    p++;
    if (*p == '"') { p++; while (*p && *p != '"' && vn < sizeof(val) - 1) val[vn++] = *p++; if (*p == '"') p++; }
    else while (*p && *p != ' ' && *p != '\t' && vn < sizeof(val) - 1) val[vn++] = *p++;
    val[vn] = 0;
    if (!set(id, key, val)) return NONE;
  }
  for (uint8_t i = 0; i < node.nkids; i++) if (build(node.kids[i], id, screen) == NONE) return NONE;
  return id;
}

// ================= status bar =================
void WraithUI::statusbar(bool on, bool top) { _sb.on = on; _sb.top = top; _dirty = _layoutDirty = true; }
void WraithUI::setStatus(StatusItem item, int16_t v) {
  if (item >= ST_COUNT) return;
  if (item == ST_BATTERY) v = v > 100 ? 100 : v < -1 ? -1 : v;
  else if (item == ST_WIFI) v = v > 4 ? 4 : v < -1 ? -1 : v;
  else if (item == ST_BLE) v = v > 2 ? 2 : v < 0 ? 0 : v;
  else if (item == ST_NOTIFY) v = v < 0 ? 0 : v;
  else v = v ? 1 : 0;
  if (_sb.v[item] != v) { _sb.v[item] = v; _dirty = true; }
}
void WraithUI::setStatusTitle(const char* text) { cpy(_sb.title, sizeof(_sb.title), text ? text : ""); _dirty = true; }
void WraithUI::setClock(int8_t hour, int8_t minute) { _sb.hh = hour; _sb.mm = minute; _dirty = true; }

// ================= permission dialog =================
void WraithUI::permissionDialog(const char* app, const PermReq* reqs, uint8_t n, PermCb cb, void* user) {
  static const char* const KEY[9] = {"perm.camera", "perm.mic", "perm.location", "perm.storage", "perm.network", "perm.bluetooth", "perm.sensors", "perm.notify", "perm.other"};
  static const char* const DEF[9] = {"Camera", "Microphone", "Location", "Storage", "Network", "Bluetooth", "Sensors", "Notifications", "Other"};
  Perm& p = _perm; p = Perm();
  cpy(p.app, sizeof(p.app), app ? tr(app) : "");
  if (n > 6) n = 6;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t k = reqs[i].kind > (uint8_t)PK_OTHER ? (uint8_t)PK_OTHER : reqs[i].kind; p.kind[i] = k;
    cpy(p.name[i], sizeof(p.name[0]), reqs[i].name ? tr(reqs[i].name) : tOr(KEY[k], DEF[k]));
  }
  p.n = n; p.sel = 1; p.cb = cb; p.user = user; p.active = true; closeDropdown(); _dirty = true;
  feedback(FB_ALERT);
}
void WraithUI::closePerm(int8_t result) {
  PermCb cb = _perm.cb; void* u = _perm.user; _perm.active = false; _dirty = true;
  feedback(FB_POPUP);
  popupResult(Q_PERMISSION, (void (*)())cb, u, result);
}
void WraithUI::permKey(Key k) {
  _dirty = true;
  if (k == KEY_LEFT) { if (_perm.sel > 0) { _perm.sel--; feedback(FB_SCROLL); } }
  else if (k == KEY_RIGHT) { if (_perm.sel < 2) { _perm.sel++; feedback(FB_SCROLL); } }
  else if (k == KEY_UP) { if (_perm.top > 0) _perm.top--; }
  else if (k == KEY_DOWN) { if (_perm.top + 1 < _perm.n) _perm.top++; }
  else if (k == KEY_OK) closePerm(_perm.sel == 0 ? PR_ALLOW : _perm.sel == 1 ? PR_DENY : PR_ONCE);
  else if (k == KEY_BACK) closePerm(PR_CANCEL);
}

// ================= context menu =================
void WraithUI::contextMenu(const char* const* items, uint8_t n, MenuCb cb, void* user) {
  if (!items || !n) return;
  Ctx& m = _ctx; m = Ctx(); m.items = items; m.n = n > 40 ? 40 : n; m.cb = cb; m.user = user; m.owner = _focus; m.mode = 0; m.active = true; _dirty = true;
  feedback(FB_POPUP);
}
void WraithUI::setContextMenu(uint8_t id, const char* const* items, uint8_t n) {
  if (!alive(id)) return;
  if (!items || !n) { _w[id].f2 &= ~F2_CONTEXT; _w[id].p2 = nullptr; _w[id].n2 = 0; return; }
  if (_w[id].type == T_CANVAS || _w[id].type == T_CALENDAR) return;                  // p2 is used by these
  _w[id].p2 = items; _w[id].n2 = n; _w[id].f2 |= F2_CONTEXT;
}
void WraithUI::openContext(uint8_t id) {
  if (!alive(id)) return;
  W& w = _w[id];
  if ((w.f2 & F2_CONTEXT) && w.p2 && w.n2) {
    Ctx& m = _ctx; m = Ctx(); m.active = true; m.items = (const char* const*)w.p2; m.n = w.n2; m.owner = id; m.ownerGen = w.gen; m.mode = 1; _dirty = true; feedback(FB_POPUP); return;
  }
  if (isText(w)) editMenu(id);
}
void WraithUI::closeCtx(int8_t result) {
  Ctx m = _ctx; _ctx.active = false; _dirty = true;
  feedback(FB_POPUP);
  if (m.mode == 0) popupResult(Q_MENU, (void (*)())m.cb, m.user, result);
  else if (result >= 0 && m.owner < WRAITH_MAX_WIDGETS && alive(m.owner) && _w[m.owner].gen == m.ownerGen) {
    if (m.mode == 1) fire(m.owner, EV_CONTEXT, result); else runEditAction(m.owner, m.act[result]);
  }
}
void WraithUI::ctxKey(Key k) {
  _dirty = true;
  if (k == KEY_UP) { if (_ctx.sel > 0) { _ctx.sel--; feedback(FB_SCROLL); } else feedback(FB_LIMIT); }
  else if (k == KEY_DOWN) { if (_ctx.sel + 1 < _ctx.n) { _ctx.sel++; feedback(FB_SCROLL); } else feedback(FB_LIMIT); }
  else if (k == KEY_OK) closeCtx((int8_t)_ctx.sel);
  else if (k == KEY_BACK) closeCtx(-1);
}

// ================= pointer / touch =================
static inline int16_t pack(int16_t x, int16_t y) { return (int16_t)(uint16_t)((x & 0xFF) | ((y & 0xFF) << 8)); }
bool WraithUI::hitChild(uint8_t id, int16_t x, int16_t y, uint8_t* out) {
  W& w = _w[id];
  if (w.type == T_FREE || !(w.flags & F_VISIBLE)) return false;
  if (x < w.ax || y < w.ay || x >= w.ax + w.w || y >= w.ay + w.h) return false;
  if (isContainer(w)) {
    int16_t ix, iy, iw, ih; innerRect(w, &ix, &iy, &iw, &ih);
    if (x >= w.ax + ix && y >= w.ay + iy && x < w.ax + ix + iw && y < w.ay + iy + ih) {
      for (int c = WRAITH_MAX_WIDGETS - 1; c >= 0; c--) {
        W& k = _w[c];
        if (k.type == T_FREE || k.parent != id) continue;
        if (w.type == T_TABVIEW && k.tab != NONE && k.tab != w.val) continue;
        if (hitChild((uint8_t)c, x, y, out)) return true;
      }
    }
  }
  *out = id; return true;
}
uint8_t WraithUI::hitTest(int16_t x, int16_t y) {
  Rect wr = workRect();
  if (x < wr.x0 || x > wr.x1 || y < wr.y0 || y > wr.y1) return NONE;
  uint8_t out = NONE;
  for (int i = WRAITH_MAX_WIDGETS - 1; i >= 0; i--)
    if (_w[i].type != T_FREE && _w[i].parent == NONE && _w[i].screen == _screen && hitChild((uint8_t)i, x, y, &out)) return out;
  return NONE;
}
bool WraithUI::popupPointer(int16_t x, int16_t y, bool) {
  if (_mb.active) {
    if (y >= _mb.bY && y < _mb.bY + _mb.bH && _mb.bW > 0) { int16_t i = (x - _mb.bX) / (_mb.bW + 4); if (x >= _mb.bX && i >= 0 && i < _mb.nb && (x - _mb.bX) % (_mb.bW + 4) < _mb.bW) { _mb.sel = (int8_t)i; closeMsg((int8_t)i); } }
    return true;
  }
  if (_perm.active) {
    if (y >= _perm.bY && y < _perm.bY + _perm.bH)
      for (int i = 0; i < 3; i++) if (x >= _perm.bx[i] && x < _perm.bx[i] + _perm.bw[i]) { closePerm(i == 0 ? PR_ALLOW : i == 1 ? PR_DENY : PR_ONCE); break; }
    return true;
  }
  if (_ctx.active) {
    if (x >= _ctx.gx && x < _ctx.gx + _ctx.gw && y >= _ctx.gy && y < _ctx.gy + _ctx.gh) { int16_t r = _ctx.top + (y - _ctx.gy - 1) / _ctx.rowH; if (r >= 0 && r < _ctx.n) closeCtx((int8_t)r); }
    else closeCtx(-1);
    return true;
  }
  if (_ddOpen != NONE) {
    if (x >= _ddG[0] && x < _ddG[0] + _ddG[2] && y >= _ddG[1] && y < _ddG[1] + _ddG[3]) {
      uint8_t id = _ddOpen; int16_t r = _w[id].top + (y - _ddG[1] - 1) / _ddG[4];
      if (r >= 0 && r < _w[id].n) { _w[id].val = r; closeDropdown(); emitValue(id, r); feedback(FB_CLICK); }
    } else closeDropdown();
    return true;
  }
  return false;
}
void WraithUI::pointerSet(uint8_t id, int16_t x, int16_t y) {
  W& w = _w[id]; int32_t range = (int32_t)w.mx - w.mn; if (range <= 0) return;
  int32_t v = w.val;
  if (w.type == T_SLIDER || w.type == T_SCALE) {
    bool vert = (w.flags & F_VERT) != 0; int16_t len = (vert ? w.h : w.w) - 8, off = w.type == T_SCALE ? 4 : 4;
    int16_t pos = vert ? (int16_t)(w.ay + w.h - off - y) * -1 + 0 : (int16_t)(x - w.ax - off);
    if (vert) pos = (int16_t)(w.ay + w.h - off - y);
    if (len < 1) len = 1;
    v = w.mn + ((int32_t)pos * range + len / 2) / len;
  } else if (w.type == T_ARC) {
    int16_t r = w.w / 2; float a = atan2f((float)(y - (w.ay + r)), (float)(x - (w.ax + r))) * 57.29578f; if (a < 0) a += 360.0f;
    float rel = a - 135.0f; if (rel < 0) rel += 360.0f;                    // 0..270 inside the ring, the gap below snaps to the nearer end
    if (rel > 270.0f) rel = rel > 315.0f ? 0.0f : 270.0f;
    v = w.mn + (int32_t)lroundf(rel / 270.0f * range);
  }
  if (w.step > 1) v = w.mn + ((v - w.mn + w.step / 2) / w.step) * w.step;
  if (v < w.mn) v = w.mn;
  if (v > w.mx) v = w.mx;
  if (v != w.val) { w.val = (int16_t)v; emitValue(id, (int16_t)v); feedback(FB_VALUE); _dirty = true; }
}
void WraithUI::pointerDown(int16_t x, int16_t y) {
  if (_ptr.down) return;
  if (popupPointer(x, y, false)) { _dirty = true; return; }
  _ptr.down = true; _ptr.dragged = false; _ptr.longFired = false; _ptr.x0 = _ptr.lx = x; _ptr.y0 = _ptr.ly = y; _ptr.t0 = _now;
  _ptr.id = NONE; _ptr.scroller = NONE; _dirty = true;
  uint8_t hit = hitTest(x, y);
  if (hit == NONE) return;
  for (uint8_t c = hit, d = 0; c != NONE && d < 8; c = _w[c].parent, d++)            // nearest scrolling container
    if ((_w[c].flags & F_SCROLL) && isContainer(_w[c])) { _ptr.scroller = c; _ptr.sx0 = _w[c].sx; _ptr.sy0 = _w[c].sy; break; }
  if (focusable(hit)) { _ptr.id = hit; setFocus(hit); _ptr.sy0 = _w[hit].val; }
  W& w = _w[hit];
  if (_ptr.id != NONE) {
    if (w.type == T_SLIDER || w.type == T_ARC || (w.type == T_SCALE && (w.flags & F_INTERACT))) pointerSet(hit, x, y);
    else if (w.type == T_BUTTON) { _flashId = hit; _flashUntil = _now + 600000UL; }
    if (w.type == T_CANVAS || w.type == T_CUSTOM) fire(hit, EV_POINTER_DOWN, pack(x - w.ax, y - w.ay));
  } else if (w.type == T_CANVAS) { _ptr.id = hit; fire(hit, EV_POINTER_DOWN, pack(x - w.ax, y - w.ay)); }
}
void WraithUI::pointerMove(int16_t x, int16_t y) {
  if (!_ptr.down) return;
  int16_t dx = x - _ptr.x0, dy = y - _ptr.y0;
  if (!_ptr.dragged && (abs(dx) > 3 || abs(dy) > 3)) { _ptr.dragged = true; if (_flashId != NONE && _flashId == _ptr.id) _flashId = NONE; }
  _ptr.lx = x; _ptr.ly = y; _dirty = true;
  if (_ptr.id != NONE && alive(_ptr.id)) {
    W& w = _w[_ptr.id];
    if (w.type == T_SLIDER || w.type == T_ARC || (w.type == T_SCALE && (w.flags & F_INTERACT))) { pointerSet(_ptr.id, x, y); return; }
    if (w.type == T_CANVAS || w.type == T_CUSTOM) { fire(_ptr.id, EV_POINTER_MOVE, pack(x - w.ax, y - w.ay)); return; }
    if (_ptr.dragged && (w.type == T_LIST || w.type == T_TABLE || w.type == T_ICONGRID || w.type == T_MENU || w.type == T_ROLLER)) {
      useFont(w); int16_t step = _lcd.fontHeight() + 2; _lcd.clearUFonts();
      int16_t rowsMoved = (int16_t)(-dy / step);                                       // drag up = later rows
      int16_t nv = _ptr.sy0 + rowsMoved * (w.type == T_ICONGRID ? (w.cols ? w.cols : 1) : 1), maxv = (int16_t)listCount(w) - 1;
      if (w.type == T_MENU) { MenuState* m = menuState(_ptr.id); if (m) { int16_t cur = m->lv[m->depth].sel; nv = imax(0, imin(nv, (int16_t)(m->lv[m->depth].n - 1))); if (nv != cur) { m->lv[m->depth].sel = (uint8_t)nv; feedback(FB_SCROLL); } } return; }
      if (w.type == T_TABLE && (w.flags & F_HEADER)) maxv--;
      nv = imax(0, imin(nv, maxv));
      if (nv != w.val) { w.val = nv; if (w.type == T_LIST) listKeepVisible(w); if (w.type == T_ROLLER) emitValue(_ptr.id, nv); feedback(FB_SCROLL); _lastScroll = _now; }
      return;
    }
  }
  if (_ptr.dragged && _ptr.scroller != NONE && alive(_ptr.scroller)) {
    W& s = _w[_ptr.scroller]; s.sy = _ptr.sy0 - dy; s.sx = _ptr.sx0 - dx; clampScroll(s); _lastScroll = _now;
  }
}
void WraithUI::pointerActivate(uint8_t id, int16_t x, int16_t y) {
  W& w = _w[id]; useFont(w); int16_t fh = _lcd.fontHeight(); _lcd.clearUFonts();
  int16_t rx = x - w.ax, ry = y - w.ay;
  switch (w.type) {
    case T_BUTTON: _flashId = id; _flashUntil = _now + 120; emitClick(id, 1); feedback(FB_CLICK); break;
    case T_TOGGLE: case T_CHECK: w.val = !w.val; emitValue(id, w.val); feedback(FB_TOGGLE); break;
    case T_LIST: { int16_t r = listTop(w) + (ry - 1) / (fh + 1); if (r >= 0 && r < (int16_t)listCount(w)) { w.val = r; emitClick(id, r); feedback(FB_CLICK); } break; }
    case T_TABLE: { int16_t rowH = fh + 2, hdr = (w.flags & F_HEADER) ? 1 : 0, r = w.top + (ry - 1) / rowH - hdr; if (r >= 0 && r < (int16_t)w.n - hdr) { w.val = r; emitClick(id, r); feedback(FB_CLICK); } break; }
    case T_ROLLER: { int16_t rowH = fh + 2, centerY = w.h / 2 - rowH / 2, delta = (ry - centerY + rowH * 8) / rowH - 8;
                     if (delta == 0) { emitClick(id, w.val); feedback(FB_CLICK); } else { int16_t nv = imax(0, imin((int16_t)(w.val + delta), (int16_t)(w.n - 1))); if (nv != w.val) { w.val = nv; emitValue(id, nv); feedback(FB_SCROLL); } } break; }
    case T_DROPDOWN: openDropdown(id); break;
    case T_TABVIEW: { int16_t hh = fh + 4; if (ry < hh && w.n) { int16_t tab = rx / imax(1, (int16_t)(w.w / w.n)); if (tab >= 0 && tab < w.n && tab != w.val) { w.val = tab; _layoutDirty = true; ensureFocus(); emitValue(id, tab); feedback(FB_SCROLL); } } break; }
    case T_INPUT: case T_TEXTAREA: {
      if (!isText(w)) break;
      if (w.type == T_INPUT) {
        int16_t inW = w.w - 6, cw = prefixWidth(w, w.val), off = cw > inW - 2 ? cw - (inW - 2) : 0, target = rx - 3 + off;
        useFont(w); int16_t best = 0, bestD = 32000, k = 0, len = (int16_t)strlen(w.txt);
        for (;;) { int16_t d = (int16_t)abs(prefixWidth(w, k) - target); if (d < bestD) { bestD = d; best = k; } if (k >= len) break; k++; while (k < len && ((uint8_t)w.txt[k] & 0xC0) == 0x80) k++; }
        _lcd.clearUFonts(); setCursor(id, best);
      } else {
        useFont(w); int16_t line = w.top + (ry - 1) / fh; const char* p = w.txt; const char* start; size_t l; int16_t n = 0, ts = (int16_t)strlen(w.txt), tl = 0;
        while (p) { const char* next = _lcd.wrapLine(p, w.w - 5, &start, &l); if (n == line) { ts = (int16_t)(start - w.txt); tl = (int16_t)l; break; } p = next; n++; }
        int16_t best = 0, bestD = 32000, k = 0; char tmp[160];
        for (;;) { int pn = imin(k, (int16_t)159); memcpy(tmp, w.txt + ts, pn); tmp[pn] = 0; int16_t d = (int16_t)abs(_lcd.textWidth(tmp) - (rx - 2)); if (d < bestD) { bestD = d; best = k; } if (k >= tl) break; k++; while (k < tl && ((uint8_t)w.txt[ts + k] & 0xC0) == 0x80) k++; }
        _lcd.clearUFonts(); setCursor(id, ts + best);
      }
      break;
    }
    case T_KEYBOARD: {
      int16_t cw = w.w / 10, chh = imax((int16_t)9, (int16_t)(w.h / 5)); int col = imax(0, imin(9, (int)(rx / imax((int16_t)1, cw)))), row = imax(0, imin(4, (int)(ry / chh))), s, e;
      kbRun(w.n, row, col, &s, &e); w.val = (int16_t)(row * 10 + s); kbPress(id); break;
    }
    case T_SPINBOX: {
      if (rx < w.w / 3 || rx > w.w * 2 / 3) {
        int32_t v = w.val + (rx < w.w / 2 ? -w.step : w.step); if (v < w.mn) v = w.mn; if (v > w.mx) v = w.mx;
        if (v != w.val) { w.val = (int16_t)v; emitValue(id, (int16_t)v); feedback(FB_VALUE); } else feedback(FB_LIMIT);
      } else { emitClick(id, w.val); feedback(FB_CLICK); }
      break;
    }
    case T_MENU: {
      MenuState* m = menuState(id); if (!m) break;
      MenuLevel& L = m->lv[m->depth]; int16_t top = (L.title && L.title[0]) ? fh + 2 : 1;
      if (ry < top && m->depth > 0) { menuBack(id); feedback(FB_CLICK); break; }
      int16_t r = L.top + (ry - top) / (fh + 2);
      if (r >= 0 && r < L.n) { L.sel = (uint8_t)r; menuEnter(id); }
      break;
    }
    case T_ICONGRID: {
      int16_t cellW, cellH, rows; gridMetrics(w, &cellW, &cellH, &rows); int cols = w.cols ? w.cols : 1;
      int16_t idx = (w.top + ry / cellH) * cols + rx / cellW;
      if (rx / cellW < cols && idx >= 0 && idx < w.n) { w.val = idx; emitClick(id, idx); feedback(FB_CLICK); }
      break;
    }
    case T_CALENDAR: {
      int16_t cellW = w.w / 7, hdr = 8; uint8_t dim = daysInMonth(w.mx, (uint8_t)w.mn), first = weekday(w.mx, (uint8_t)w.mn, 1);
      int16_t rows = (first + dim + 6) / 7, rowH = imax((int16_t)6, (int16_t)((w.h - hdr) / (rows + 1)));
      if (ry < hdr) {
        int m = w.mn, yr = w.mx; if (rx < w.w / 4) m--; else if (rx > w.w * 3 / 4) m++; else break;
        if (m < 1) { m = 12; yr--; } if (m > 12) { m = 1; yr++; }
        setDate(id, (int16_t)yr, (uint8_t)m, (uint8_t)w.val); emitValue(id, w.val); feedback(FB_SCROLL);
      } else {
        int16_t row = (ry - hdr) / rowH - 1, col = rx / cellW, d = row * 7 + col - first + 1;
        if (row >= 0 && col < 7 && d >= 1 && d <= dim) { bool same = d == w.val; w.val = (int16_t)d; if (same) emitClick(id, d); else emitValue(id, d); feedback(FB_CLICK); }
      }
      break;
    }
    case T_CUSTOM: case T_CANVAS: fire(id, EV_POINTER_UP, pack(rx, ry)); emitClick(id, pack(rx, ry)); break;
    default: break;
  }
  _dirty = true;
}
void WraithUI::pointerUp(int16_t x, int16_t y) {
  if (!_ptr.down) return;
  _ptr.down = false; _dirty = true;
  uint8_t id = _ptr.id;
  if (_flashId == id && id != NONE && _w[id].type == T_BUTTON) _flashId = NONE;
  if (id != NONE && alive(id)) {
    W& w = _w[id];
    if ((w.type == T_CANVAS || w.type == T_CUSTOM) && _ptr.dragged) fire(id, EV_POINTER_UP, pack(x - w.ax, y - w.ay));
    else if (!_ptr.dragged && !_ptr.longFired && x >= w.ax && x < w.ax + w.w && y >= w.ay && y < w.ay + w.h) {
      if (w.type != T_SLIDER && w.type != T_ARC && !(w.type == T_SCALE)) pointerActivate(id, x, y);
    }
  }
  _ptr.id = NONE; _ptr.scroller = NONE;
}
void WraithUI::pointer(int16_t x, int16_t y, bool down) {
  if (down && !_ptr.lastDown) pointerDown(x, y);
  else if (down) pointerMove(x, y);
  else if (_ptr.lastDown) pointerUp(x, y);
  _ptr.lastDown = down;
}
