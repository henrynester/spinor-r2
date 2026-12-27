#ifndef FOC_MATH_HPP
#define FOC_MATH_HPP

#include <cmath>
#include <numbers>

struct Abc {
  float a;
  float b;
  float c;
};

struct Dq {
  float d;
  float q;
};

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

constexpr float kSqrtTwoThirds = 0.816496580927726f;
constexpr float kHalfSqrtThree = 0.8660254037844386f;
constexpr float kHalf = 0.5f;

 static void DqTransform(const CosSin& phase_cos_sin, const Abc& abc, Dq& dq) {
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

 static void InverseDqTransform(const CosSin& phase_cos_sin, const Dq& dq,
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

 static void SpaceVectorModulation(const Abc& v_abc, Abc& duty_abc,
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

#endif