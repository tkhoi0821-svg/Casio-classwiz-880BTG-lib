// WraithTelex - Vietnamese Telex input engine (pure functions, no UI or LCD dependency).   Author: GrayKazu
//
// Typing "aa" gives a-circumflex, "dd" gives d-stroke, "uow" gives the horned pair, and s f r x j z are the tone keys.
// The engine works on the word before the cursor: WraithUI cuts that word out of the input, asks apply() what the typed
// key turns it into and puts the result back (WraithUI does this for you when Telex is on, see WraithUI::setTelex).
//
//   char out[40];
//   int n = WraithTelex::apply("tie\xE1\xBA\xBF", 6, 'n', 0, out, sizeof(out));     // -1: "n" is just a letter
//
// Rules are checked against Vietnamese syllable structure (onset + vowel group + coda, tone limits on c/ch/p/t endings), so
// most English words are left alone ("first", "class"); a key that would make an impossible syllable is typed as a letter.
// Pressing the same key again undoes a transformation and types the key ("aaa" gives "aa", "ass" gives "as").
#pragma once
#include <stdint.h>
#include <stddef.h>

class WraithTelex {
 public:
  enum Opt : uint8_t {
    MODERN_TONE = 1,   // tone on the second vowel of oa / oe / uy (hoa-huyen = "hòa", "thủy"); off = classic ("hoà", "thuỷ")
    NO_INITIAL_W = 2   // a lone "w" stays "w" instead of becoming "ư"
  };
  // word = the text from the start of the current word to the cursor (UTF-8), key = the ASCII letter just typed.
  // Returns the length of the replacement for the whole word (written to out, NUL terminated), or -1 when the key is a plain
  // letter that the caller should insert as it is.
  static int apply(const char* word, size_t wordLen, char key, uint8_t opts, char* out, size_t cap);
  // Byte offset where the word before `cursor` starts (letters of the Latin / Vietnamese alphabet, at most 15).
  static size_t wordStart(const char* text, size_t cursor);
  // Decode one UTF-8 character at s (returns bytes used, 0 at the end of string / on bad data).
  static int decode(const char* s, uint32_t* cp);
  // Is this code point a letter the engine understands (ASCII letter, Vietnamese vowel with marks, d-stroke)?
  static bool isLetter(uint32_t cp);
};
