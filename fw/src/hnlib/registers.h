// #include <cstdint>
// #include <span>

// #include "serdes.h"

// struct Data {
//   float x;
//   float y;
//   struct Sub {
//     uint16_t a;
//     float b;
//   };
//   Sub sub1;
//   Sub sub2;
//   uint16_t z;
// };

// Data data;

// enum class RegAccess { RW, RO };
// enum class WireType {
//   Float,
//   Uint32,
//   Int32,
//   Uint16,
//   Int16,
//   Uint8,
//   Int8,
//   Bool,
// };
// using enum RegAccess;
// using enum WireType;
// #define REG_MAP(X)                                \
//   X(0x0024, RW, data.x, Int8, 0.0f, -1.0f, +1.0f) \
//   X(0x0103, RW, data.sub1.a, Uint16, 0, 123, 700) \
//   X(0x0204, RW, data.sub2.b, Uint32, 3.14f, -50.0f, +25.0f)

// // #define HN_GEN_ENUM_ENTRY(address, access, field, wiretype, default, min,
// // max)

// class Codec {
//  public:
//   template <typename Ti, WireType To>
//   static bool Encode(Ti value, std::span<uint8_t> out) {
//     if (out.size() != sizeof(Ti)) return false;

//     if constexpr (std::is_same_v<T, float>) {
//       uint32_t bits = std::bit_cast<uint32_t>(value);
//       out[0] = static_cast<uint8_t>(bits >> 0);
//       out[1] = static_cast<uint8_t>(bits >> 8);
//       out[2] = static_cast<uint8_t>(bits >> 16);
//       out[3] = static_cast<uint8_t>(bits >> 24);
//     } else if constexpr (std::is_same_v<T, uint16_t>) {
//       out[0] = static_cast<uint8_t>(value >> 0);
//       out[1] = static_cast<uint8_t>(value >> 8);
//     }
//     return true;
//   }
//   template <typename T>
//   static bool Decode(std::span<uint8_t> in, T& value) {
//     if (in.size() != sizeof(T)) return false;

//     if constexpr (std::is_same_v<T, float>) {
//       uint32_t bits = (static_cast<uint32_t>(in[0]) << 0) |
//                       (static_cast<uint32_t>(in[1]) << 8) |
//                       (static_cast<uint32_t>(in[2]) << 16) |
//                       (static_cast<uint32_t>(in[3]) << 24);
//       value = std::bit_cast<float>(bits);
//     } else if constexpr (std::is_same_v<T, uint16_t>) {
//       value = (static_cast<uint16_t>(in[0]) << 0) |
//               (static_cast<uint16_t>(in[1]) << 8);
//     }
//     return true;
//   }
// };

// class RegisterMap {
//  public:
//   bool ReadRegister(uint16_t address, std::span<uint8_t> out) {
//     switch (address) {
// #define GEN_READ_CASE(address, access, field, wiretype, default, min, max) \
//   case address:                                                            \
//     return Codec::Encode<wiretype>();
//     }
//   }
// }