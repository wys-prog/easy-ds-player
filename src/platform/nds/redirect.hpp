#pragma once

#include <memory>

template<typename T>
struct NoDelete {
  void operator()(T*) const noexcept {}
};

template<typename T>
using dtcm_unique_ptr = std::unique_ptr<T, NoDelete<T>>;