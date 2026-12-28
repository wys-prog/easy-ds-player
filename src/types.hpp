#pragma once

#include <type_traits>

#if defined(__NDS__) || defined(__3DS__)
using is_nds_like = std::true_type;
#else
using is_nds_like = std::false_type;
#endif

template <typename Heavy, typename Light>
using choose_for_target_t = std::conditional_t<is_nds_like::value, Light, Heavy>;

using position = choose_for_target_t<int, short>;
using floating = choose_for_target_t<float, double>;
using tonedtyp = choose_for_target_t<uint16_t, int>;