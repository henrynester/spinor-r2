#pragma once

#include <concepts>

namespace hnlib {
namespace core {

template <typename T>
constexpr bool dependent_false = false;

}  // namespace core

namespace serdes {

template <typename T>
class NameValuePair {
 public:
  NameValuePair(T* const value, const char* name)
      : value_(value), name_(name) {}

  const T& get_value() const { return *value_; }
  void set_value(const T& value) { *value_ = value; }

  T* value() const { return value_; }
  const char* name() const { return name_; }

 private:
  T* const value_;
  const char* const name_;
};

template <typename Derived>
class VisitorBase;

template <typename V>
concept ImplementsVisitor = std::derived_from<V, VisitorBase<V>>;

template <typename T, typename V>
concept AcceptsVisitor =
    ImplementsVisitor<V> && requires(T obj, V visitor) { obj.Accept(visitor); };

template <typename Derived>
class VisitorBase {
 public:
  template <typename T>
  void Visit(NameValuePair<T> nvp) {
    static_cast<Derived&>(*this).VisitHelper(nvp);
    if constexpr (AcceptsVisitor<T, Derived>) {
      nvp.value()->Accept(static_cast<Derived&>(*this));
    }
  }
};
}  // namespace serdes
}  // namespace hnlib

#define HN_NVP(var) hnlib::serdes::NameValuePair(&var, #var)

#define AS_STRUCT_FIELD(name, type) type name;

#define AS_VISIT_CALL(name, type) v.Visit(HN_NVP(name));

#define HN_BUILD_STRUCT(FIELDS)  \
  FIELDS(AS_STRUCT_FIELD)        \
  template <ImplementsVisitor V> \
  void Accept(V& visitor) {      \
    FIELDS(AS_VISIT_CALL)        \
  }

// #define X(name, type) serdes.Visit(hnlib::serdes::NameValuePair(&name,
// #name));
// #define HN_STRUCT_ACCEPT(FIELDS) \
//   template <typename Serdes>     \
//   void Accept(SerDes& serdes) {  \
//     FIELDS                       \
//   }
// #undef X