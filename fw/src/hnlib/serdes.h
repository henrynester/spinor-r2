#pragma once

#include <string>
#include <string_view>
#include <tuple>

namespace hnlib {
namespace serdes {

template <typename Class, typename Member>
struct Field {
  using class_type = Class;
  using member_type = Member;

  std::string_view name;
  Member Class::* pointer;
};

template <typename Class, typename Member>
constexpr auto MakeField(std::string_view name, Member Class::* pointer) {
  return Field<Class, Member>{name, pointer};
}

template <class T>
struct reflect;

template <typename T>
concept Reflected = requires { reflect<T>::fields; };

// template <typename Derived>
// class VisitorBase {
//  public:
// template <typename T>
// // void Visit(T& obj) {
//     generic behavior for visitor base class.
//     switch between a struct type or a primitive type.
// if constexpr (hnlib::serdes::Reflected<T>) {
// std::apply(
// [&](auto... members) {
// (static_cast<Derived&>(*this).Visit(obj.*(members.pointer)), ...);
// },
// reflect<T>::fields);
// } else {
// static_cast<Derived&>(*this).VisitHelper(obj);
// }
// }
// };

template <typename Derived>
class VisitorBase {
 public:
  template <typename T>
  void Visit(T& obj, std::string_view path = {}) {
    // generic behavior for visitor base class.
    // handles recursion into nested types.
    if constexpr (hnlib::serdes::Reflected<T>) {
      std::apply(
          [&](auto... members) {
            (Visit(obj.*(members.pointer),
                   path.empty()
                       ? members.name
                       : std::string(path) + "." + std::string(members.name)),
             ...);
          },
          reflect<T>::fields);
    } else {
      static_cast<Derived&>(*this).VisitHelper(obj, path);
    }
  }
};

}  // namespace serdes
namespace core {

// for generating compile-time errors
template <typename T>
constexpr bool dependent_false = false;

}  // namespace core
}  // namespace hnlib

#define HNLIB_GEN_STRUCT_HELPER(name, type) type name;
#define HNLIB_GEN_STRUCT(msgname, MSG) \
  struct msgname {                     \
    MSG(HNLIB_GEN_STRUCT_HELPER)       \
  };

#define HNLIB_GEN_REFLECT_HELPER(name, type) \
  hnlib::serdes::MakeField(#name, &T::name),
#define HNLIB_GEN_REFLECT(msgname, MSG)                                       \
  HNLIB_GEN_STRUCT(msgname, MSG)                                              \
  template <>                                                                 \
  struct hnlib::serdes::reflect<msgname> {                                    \
    using T = msgname;                                                        \
    static constexpr auto fields = std::tuple{MSG(HNLIB_GEN_REFLECT_HELPER)}; \
  };
//

// don't ask.
#define COMMA ,