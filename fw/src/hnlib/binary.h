#pragma once

// #include <concepts>
#include <cstdint>
#include <vector>

#include "serdes.h"

namespace hnlib {
namespace serdes {

class ByteStream {
 public:
  ByteStream& operator<<(uint8_t value) {
    buffer_.push_back(value);
    return *this;
  }

  ByteStream& operator>>(uint8_t& value) {
    if (!buffer_.empty()) {
      value = buffer_.front();
      buffer_.erase(buffer_.begin());
    } else {
      // deserializer asked for more bytes than exist -> ERROR (still need to
      // return) still waiting for data -> async suspend this task
    }
    return *this;
  }

  const std::vector<uint8_t>& buffer() { return buffer_; }

 private:
  std::vector<uint8_t> buffer_;
};

template <typename T>
struct is_std_array : std::false_type {};
template <typename T, std::size_t N>
struct is_std_array<std::array<T, N>> : std::true_type {};
template <typename T>
concept IsStdArray = is_std_array<T>::value;

// template <typename T>
// struct is_variant : std::false_type {};
// template <typename... Args>
// struct is_variant<std::variant<Args...>> : std::false_type {};
// template <typename T>
// concept IsVariant = is_variant<T>::value;

template <typename T>
struct binary_size;

template <typename T>
inline constexpr std::size_t binary_size_v = binary_size<T>::value;

template <typename T>
constexpr std::size_t binary_size_reflected() {
  return std::apply(
      []<typename... F>(F...) {
        return (binary_size_v<typename F::member_type> + ...);
      },
      reflect<T>::fields);
}

template <typename T>
  requires std::is_arithmetic_v<T>
struct binary_size<T> {
  static constexpr size_t value = sizeof(T);
  uint8_t x;
};

template <typename T>
  requires IsStdArray<T>
struct binary_size<T> {
  static constexpr size_t value = sizeof(T) + 1;
};

template <typename T>
  requires Reflected<T>
struct binary_size<T> {
  static constexpr size_t value = binary_size_reflected<T>();
};

class BinarySerializer : public VisitorBase<BinarySerializer> {
 public:
  BinarySerializer(ByteStream& os) : os_(os) {}
  template <hnlib::serdes::Reflected T>
  void Serialize(T& obj) {
    Visit(obj);
  }
  template <typename T>
  void VisitHelper(T& obj, std::string_view path = {}) {
    // floating point
    if constexpr (std::is_same_v<T, float>) {
      uint32_t bits = std::bit_cast<uint32_t>(obj);
      os_ << static_cast<uint8_t>(bits >> 0);
      os_ << static_cast<uint8_t>(bits >> 8);
      os_ << static_cast<uint8_t>(bits >> 16);
      os_ << static_cast<uint8_t>(bits >> 24);
    }
    // unsigned integer
    else if constexpr (std::is_same_v<T, uint32_t>) {
      uint32_t bits = obj;
      os_ << static_cast<uint8_t>(bits >> 0);
      os_ << static_cast<uint8_t>(bits >> 8);
      os_ << static_cast<uint8_t>(bits >> 16);
      os_ << static_cast<uint8_t>(bits >> 24);
    } else if constexpr (std::is_same_v<T, uint16_t>) {
      uint16_t bits = obj;
      os_ << static_cast<uint8_t>(bits >> 0);
      os_ << static_cast<uint8_t>(bits >> 8);
    } else if constexpr (std::is_same_v<T, uint8_t>) {
      uint8_t bits = obj;
      os_ << bits;
    }
    // signed integer
    else if constexpr (std::is_same_v<T, int32_t>) {
      uint32_t bits = std::bit_cast<uint32_t>(obj);
      os_ << static_cast<uint8_t>(bits >> 0);
      os_ << static_cast<uint8_t>(bits >> 8);
      os_ << static_cast<uint8_t>(bits >> 16);
      os_ << static_cast<uint8_t>(bits >> 24);
    } else if constexpr (std::is_same_v<T, int16_t>) {
      uint16_t bits = std::bit_cast<uint16_t>(obj);
      os_ << static_cast<uint8_t>(bits >> 0);
      os_ << static_cast<uint8_t>(bits >> 8);
    } else if constexpr (std::is_same_v<T, int8_t>) {
      uint8_t bits = std::bit_cast<uint8_t>(obj);
      os_ << bits;
    }
    // boolean
    else if constexpr (std::is_same_v<T, bool>) {
      const uint8_t bits = obj ? 1 : 0;
      os_ << bits;
    }
    // char
    else if constexpr (std::is_same_v<T, char>) {
      os_ << static_cast<uint8_t>(obj);
    }
    // enum
    // TODO: varuint for value
    else if constexpr (std::is_enum_v<T> &&
                       std::is_same_v<std::underlying_type<T>, uint8_t>) {
      os_ << static_cast<uint8_t>(obj);
    }
    // TODO: union
    // fixed-length array
    else if constexpr (IsStdArray<T>) {
      for (auto& item : obj) {
        VisitHelper(item);
      }
    }
    // TODO: variable-length array
    else {
      static_assert(hnlib::core::dependent_false<T>,
                    "Type is not serializable");
    }
    // TODO
    // varuint
    // array
    // else if constexpr (std::is_array_v<T>) {
    // }

    // advance pointer
    // ptr_ = ptr_.subspan(sizeof(T));
  }

 private:
  ByteStream& os_;
};

// // A helper function to create a variant from a runtime index
// template <typename Variant>
// Variant make_variant_at_index(std::size_t index) {
//   // Check if the runtime index is within the variant's bounds
//   if (index >= std::variant_size_v<Variant>) {
//     // TODO: error
//   }

//   Variant result;

//   // Use an index sequence to loop through all possible compile-time indices
//   [&]<std::size_t... Is>(std::index_sequence<Is...>) {
//     // Fold expression: iterates over all elements.
//     // If the runtime index matches the compile-time 'Is', construct the
//     // variant.
//     ((index == Is ? (result.template emplace<Is>(), 0) : 0), ...);
//   }(std::make_index_sequence<std::variant_size_v<Variant>>{});

//   return result;
// }

class BinaryDeserializer : public VisitorBase<BinaryDeserializer> {
 public:
  BinaryDeserializer(ByteStream& is) : is_(is) {}
  template <hnlib::serdes::Reflected T>
  void Deserialize(T& obj) {
    Visit(obj);
  }

  template <typename T>
  void VisitHelper(T& obj, std::string_view path = {}) {
    // float
    if constexpr (std::is_same_v<T, float>) {
      uint8_t b0, b1, b2, b3;
      is_ >> b0 >> b1 >> b2 >> b3;
      uint32_t bits =
          (static_cast<uint32_t>(b0) << 0) | (static_cast<uint32_t>(b1) << 8) |
          (static_cast<uint32_t>(b2) << 16) | (static_cast<uint32_t>(b3) << 24);
      obj = std::bit_cast<float>(bits);
    }
    // unsigned integer
    else if constexpr (std::is_same_v<T, uint32_t>) {
      uint8_t b0, b1, b2, b3;
      is_ >> b0 >> b1 >> b2 >> b3;
      uint32_t bits =
          (static_cast<uint32_t>(b0) << 0) | (static_cast<uint32_t>(b1) << 8) |
          (static_cast<uint32_t>(b2) << 16) | (static_cast<uint32_t>(b3) << 24);
      obj = bits;
    } else if constexpr (std::is_same_v<T, uint16_t>) {
      uint8_t b0, b1;
      is_ >> b0 >> b1;
      uint16_t bits =
          (static_cast<uint32_t>(b0) << 0) | (static_cast<uint32_t>(b1) << 8);
      obj = bits;
    } else if constexpr (std::is_same_v<T, uint8_t>) {
      is_ >> obj;
    }
    // signed integer
    else if constexpr (std::is_same_v<T, int32_t>) {
      uint8_t b0, b1, b2, b3;
      is_ >> b0 >> b1 >> b2 >> b3;
      uint32_t bits =
          (static_cast<uint32_t>(b0) << 0) | (static_cast<uint32_t>(b1) << 8) |
          (static_cast<uint32_t>(b2) << 16) | (static_cast<uint32_t>(b3) << 24);
      obj = std::bit_cast<int32_t>(bits);
    } else if constexpr (std::is_same_v<T, int16_t>) {
      uint8_t b0, b1;
      is_ >> b0 >> b1;
      uint16_t bits =
          (static_cast<uint32_t>(b0) << 0) | (static_cast<uint32_t>(b1) << 8);
      obj = std::bit_cast<int16_t>(bits);
    } else if constexpr (std::is_same_v<T, int8_t>) {
      uint8_t bits;
      is_ >> bits;
      obj = std::bit_cast<int8_t>(bits);
    }
    // boolean
    else if constexpr (std::is_same_v<T, bool>) {
      uint8_t bits;
      is_ >> bits;
      obj = (bits != 0);  // TODO: check for invalid values (not 0 or 1)
    }
    // char
    else if constexpr (std::is_same_v<T, char>) {
      uint8_t bits;
      is_ >> bits;
      obj = static_cast<char>(bits);
    }
    // enum
    // TODO: varuint for value
    else if constexpr (std::is_enum_v<T> &&
                       std::is_same_v<std::underlying_type<T>, uint8_t>) {
      uint8_t bits;
      is_ >> bits;
      obj = static_cast<T>(bits);  // TODO: check for invalid enum values
    }
    // arrays
    else if constexpr (IsStdArray<T>) {
      for (auto& item : obj) {
        VisitHelper(item);
      }
    } else {
      static_assert(hnlib::core::dependent_false<T>,
                    "Type is not serializable");
    }
  }

 private:
  ByteStream& is_;
};

}  // namespace serdes
}  // namespace hnlib