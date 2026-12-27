#pragma once

#include <cmath>
#include <numbers>

#include "hnlib/serdes.h"

#define ABC_FIELDS(X) \
  X(a, float)         \
  X(b, float)         \
  X(c, float)

HNLIB_GEN_REFLECT(Abc, ABC_FIELDS)

#define DQ_FIELDS(X) \
  X(d, float)        \
  X(q, float)

HNLIB_GEN_REFLECT(Dq, DQ_FIELDS)

struct CosSin {
  float cos;
  float sin;
  // todo: optimize with CORDIC when on STM32
  static CosSin Compute(float phase) {
    return {
        .cos = std::cos(phase),
        .sin = std::sin(phase),
    };
  }
};

constexpr float kSqrtTwoThirds =
    std::numbers::sqrt2_v<float> / std::numbers::sqrt3_v<float>;
constexpr float kHalfSqrtThree = std::numbers::sqrt3_v<float> * 0.5;
constexpr float kHalf = 0.5;

inline void DqTransform(const CosSin& phase_cos_sin, const Abc& abc, Dq& dq) {
  const auto [cos, sin] = phase_cos_sin;
  const auto [a, b, c] = abc;

  dq = {
      .d = kSqrtTwoThirds *                              //
           ((cos)*a +                                    //
            (-kHalf * cos + kHalfSqrtThree * sin) * b +  //
            (-kHalf * cos - kHalfSqrtThree * sin) * c),
      .q = kSqrtTwoThirds *                             //
           ((-sin) * a +                                //
            (kHalfSqrtThree * cos + kHalf * sin) * b +  //
            (-kHalfSqrtThree * cos + kHalf * sin) * c),
  };
}

inline void InverseDqTransform(const CosSin& phase_cos_sin, const Dq& dq,
                               Abc& abc) {
  const auto [cos, sin] = phase_cos_sin;
  const auto [d, q] = dq;

  abc = {
      .a = kSqrtTwoThirds * ((cos)*d + (-sin) * q),
      .b = kSqrtTwoThirds * ((-kHalf * cos + kHalfSqrtThree * sin) * d +
                             (kHalfSqrtThree * cos + kHalf * sin) * q),
      .c = kSqrtTwoThirds * ((-kHalf * cos - kHalfSqrtThree * sin) * d +
                             (-kHalfSqrtThree * cos + kHalf * sin) * q),
  };
}

inline void SpaceVectorModulation(const Abc& v_abc, Abc& duty_abc,
                                  const float v_bus, const float recip_v_bus) {
  const float smallest = fminf(v_abc.a, fminf(v_abc.b, v_abc.c));
  const float largest = fmaxf(v_abc.a, fmaxf(v_abc.b, v_abc.c));
  const float center = 0.5f * (v_bus - (smallest + largest));
  duty_abc = {
      .a = (v_abc.a + center) * recip_v_bus,
      .b = (v_abc.b + center) * recip_v_bus,
      .c = (v_abc.c + center) * recip_v_bus,
  };
}