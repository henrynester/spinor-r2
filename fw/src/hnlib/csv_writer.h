#pragma once

#include <ostream>

#include "serdes.h"

namespace hnlib {
namespace serdes {
class CsvSerializer : public VisitorBase<CsvSerializer> {
 public:
  CsvSerializer(std::ostream& stream) : stream_(stream) {}
  template <Reflected Serializable>
  void Serialize(Serializable& obj) {
    Visit(obj);
    stream_ << "\n";
  }
  template <typename T>
  void VisitHelper(T& obj, std::string_view path) {
    // numbers
    if constexpr (std::is_arithmetic_v<T>) {
      stream_ << obj << ",";
    }
    // enums: convert to number
    else if constexpr (std::is_enum_v<T>) {
      stream_ << static_cast<std::underlying_type_t<T>>(obj) << ",";
    } else {
      static_assert(hnlib::core::dependent_false<T>,
                    "Type is not serializable");
    }
  }

 private:
  std::ostream& stream_;
};

class CsvSchemaSerializer : public VisitorBase<CsvSchemaSerializer> {
 public:
  CsvSchemaSerializer(std::ostream& stream) : stream_(stream) {}
  template <Reflected Serializable>
  void Serialize(Serializable& obj) {
    // std::string path = "";
    Visit(obj);
    stream_ << "\n";
  }
  template <typename T>
  void VisitHelper(T& obj, std::string_view path) {
    stream_ << path << ",";
  }

 private:
  std::ostream& stream_;
  // std::string path{};
};

}  // namespace serdes
}  // namespace hnlib