#include <array>
#include <iostream>
#include <string>
//
#include "doctest.h"
//
#include "hnlib/binary.h"
#include "hnlib/serdes.h"

#define MSG_VECTOR3(X) \
  X(x, float)          \
  X(y, float)          \
  X(z, float)

#define MSG_NAVSTATE(X) \
  X(position, Vector3)  \
  X(velocity, Vector3)  \
  X(fix, bool)          \
  X(temp, float)        \
  X(name, std::array<char COMMA 16>)

HNLIB_GEN_REFLECT(Vector3, MSG_VECTOR3)
HNLIB_GEN_REFLECT(NavState, MSG_NAVSTATE)

TEST_SUITE("serdes") {
  TEST_CASE("Binary serdes round trip") {
    // serialize
    NavState navstate{
        .position = {1.0f, 2.0f, 3.0f},
        .velocity = {0.0f, 5.0f, -0.3f},
        .fix = true,
        .temp = 23.8f,
    };

    // check correct size
    CHECK_EQ(hnlib::serdes::binary_size_v<NavState>, 46);

    // correct way to convert string to std array
    std::string name = "USS Enterprise";
    size_t copy_size = std::min(name.size(), navstate.name.size() - 1);
    std::copy(name.begin(), name.begin() + copy_size, navstate.name.begin());
    navstate.name[copy_size] = '\0';

    hnlib::serdes::ByteStream os{};
    hnlib::serdes::BinarySerializer ser{os};
    ser.Serialize(navstate);

    const auto expect = std::vector<uint8_t>{
        0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x40, 0x40,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x40, 0x9a, 0x99, 0x99, 0xbe,
        0x01, 0x66, 0x66, 0xbe, 0x41, 0x55, 0x53, 0x53, 0x20, 0x45, 0x6e, 0x74,
        0x65, 0x72, 0x70, 0x72, 0x69, 0x73, 0x65, 0x00, 0x00,
    };

    CHECK(os.buffer() == expect);

    // deserialize
    NavState navstate_roundtrip{};
    hnlib::serdes::BinaryDeserializer des{os};
    des.Deserialize(navstate_roundtrip);

    // spot check
    CHECK(navstate.position.x == navstate_roundtrip.position.x);
    CHECK(navstate.temp == navstate_roundtrip.temp);
    CHECK(navstate.name[4] == navstate_roundtrip.name[4]);
  }
  // TEST_CASE("Binary serdes round trip") {
  //   Vector3 msg{0.1f, 0.2f, 0.3f};
  //   Vector3 roundtrip_msg{};
  //   hnlib::serdes::ByteStream nwk{};
  //   hnlib::serdes::BinarySerializer ser{nwk};
  //   hnlib::serdes::BinaryDeserializer des{nwk};
  //   ser.Serialize(msg);
  //   des.Deserialize(roundtrip_msg);
  //   CHECK(msg.x == roundtrip_msg.x);
  //   CHECK(msg.y == roundtrip_msg.y);
  //   CHECK(msg.z == roundtrip_msg.z);
  // }
}