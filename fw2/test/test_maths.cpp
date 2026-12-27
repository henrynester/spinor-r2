
#include <gtest/gtest.h>
#include "maths.hpp"

TEST(MathsTest, SmallNumberAdd)
{
    EXPECT_EQ(add(2,5), 7);
}
