#pragma once

#include <string_view>

namespace tiny {

  template <typename Char>
  class Small_Basic_String {
  private:
    Char* ptr;
    unsigned cap; // NDS cannot go over 4MB anyways..

  public:
    std::basic_string_view<Char> asView() const {
      return std::basic_string_view<Char>{ptr, cap};
    }
  };

  using SmallString = Small_Basic_String<char>;
  using SmallString16 = Small_Basic_String<char16_t>;
  using SmallString32 = Small_Basic_String<char32_t>;
}