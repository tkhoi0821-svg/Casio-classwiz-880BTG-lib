// WraithTelex: typing simulations (key sequence -> expected text)
#include <string>
#include <stdio.h>
#include "WraithTelex.h"
static int fails = 0;
static std::string type(const char* keys, uint8_t opts = WraithTelex::MODERN_TONE) {
  std::string buf;
  for (const char* k = keys; *k; k++) {
    char c = *k;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) { buf += c; continue; }
    size_t ws = WraithTelex::wordStart(buf.c_str(), buf.size()); char out[48];
    int r = WraithTelex::apply(buf.c_str() + ws, buf.size() - ws, c, opts, out, sizeof(out));
    if (r >= 0) buf = buf.substr(0, ws) + out; else buf += c;
  }
  return buf;
}
static void T(const char* keys, const char* want, uint8_t opts = WraithTelex::MODERN_TONE) {
  std::string got = type(keys, opts);
  if (got != want) { printf("FAIL \"%s\": got \"%s\" want \"%s\"\n", keys, got.c_str(), want); fails++; }
}
int main() {
  // plain letters and numbers pass through
  T("hello", "hello"); T("abc 123", "abc 123"); T("", "");
  // basics: modifiers
  T("aa", "â"); T("ee", "ê"); T("oo", "ô"); T("aw", "ă"); T("ow", "ơ"); T("uw", "ư"); T("dd", "đ"); T("w", "ư");
  T("DD", "Đ"); T("Dd", "Đ"); T("AA", "Â"); T("Aa", "Â");
  // tones on one vowel
  T("as", "á"); T("af", "à"); T("ar", "ả"); T("ax", "ã"); T("aj", "ạ"); T("asz", "a"); T("ajs", "á");
  T("ees", "ế"); T("ooj", "ộ"); T("uwf", "ừ"); T("owr", "ở");
  // whole words
  T("vieejt", "việt"); T("Vieejt", "Việt"); T("VIEEJT", "VIỆT");
  T("tieesng", "tiếng"); T("tieengs", "tiếng"); T("nguwowfi", "người"); T("ddwowcj", "được");
  T("dduowcj", "được"); T("dduwowcj", "được"); T("Dduwowngf", "Đường");
  T("muoons", "muốn"); T("toois", "tối"); T("nghieeng", "nghiêng"); T("khuyeens", "khuyến");
  T("quas", "quá"); T("quyr", "quỷ"); T("giaf", "già"); T("gif", "gì"); T("giuwx", "giữ");
  T("truwowngf", "trường"); T("thuwowng", "thương"); T("nuwowcs", "nước"); T("muwa", "mưa"); T("muaw", "mưa");
  T("xin chaof cacs banj", "xin chào các bạn");
  T("Vieetj Nam", "Việt Nam"); T("tieengs Vieetj", "tiếng Việt");
  T("hoaf", "hòa"); T("hoaf", "hoà", 0); T("thuyr", "thủy"); T("thuyr", "thuỷ", 0); T("khoer", "khỏe"); T("khoer", "khoẻ", 0);
  T("toans", "toán"); T("hoajt", "hoạt"); T("toafn", "toàn"); T("huyeenf", "huyền");
  T("nhaf", "nhà"); T("chuaf", "chùa"); T("muas", "múa"); T("mias", "mía"); T("baif", "bài"); T("khoongr", "khổng");
  T("yeeu", "yêu"); T("yeeus", "yếu"); T("oais", "oái"); T("ngoaif", "ngoài"); T("uwui", "ưui");
  // tone before the last letters, tone moves when the vowel group grows
  T("toas", "tóa"); T("toas", "toá", 0); T("hof", "hò"); T("hofa", "hòa"); T("hoajn", "hoạn");
  // undo
  T("aaa", "aa"); T("aaaa", "aaa"); T("ass", "as"); T("ww", "w"); T("ddd", "dd"); T("eee", "ee"); T("ooo", "oo"); T("uww", "w"); T("aww", "aw"); T("oww", "ow");
  T("sas", "sá"); T("tas", "tá"); T("taff", "taf"); T("vieejtj", "viêtj");
  // tones that cannot happen
  T("hocf", "hocf"); T("hocs", "hóc"); T("hocj", "học"); T("cacr", "cacr"); T("cap", "cap"); T("caps", "cáp");
  // English words mostly survive
  T("first", "first"); T("class", "class"); T("star", "star"); T("jazz", "jazz"); T("test", "tét");   // known Telex quirk: s after a vowel is a tone
  T("problem", "problem"); T("mouse", "mouse");
  // options
  T("window", "ưindow"); T("window", "window", WraithTelex::MODERN_TONE | WraithTelex::NO_INITIAL_W);
  // word boundaries: only the current word changes
  T("aa bb aa", "â bb â"); T("a,as", "a,á"); T("xin-chaof", "xin-chào");
  // uppercase keys
  T("TOANS", "TOÁN"); T("DDuwowcj", "Được"); T("UWOWNG", "ƯƠNG");
  // placement helpers
  if (WraithTelex::wordStart("xin chào", 9) != 4) { printf("FAIL wordStart\n"); fails++; }
  if (!WraithTelex::isLetter(0x1EA1) || WraithTelex::isLetter('1') || !WraithTelex::isLetter(0x111)) { printf("FAIL isLetter\n"); fails++; }
  printf(fails ? "TELEX %d FAILED\n" : "TELEX OK\n", fails);
  return fails;
}
