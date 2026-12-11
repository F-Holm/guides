// Plain tests, and a value-parameterized round-trip test.
#include <cstdint>
#include <limits>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "shorty/base62.hpp"

using shorty::decode;
using shorty::encode;

TEST(Base62, EncodesKnownValues) {
    EXPECT_EQ(encode(0), "0");
    EXPECT_EQ(encode(61), "Z");
    EXPECT_EQ(encode(62), "10");
    EXPECT_EQ(encode(3843), "ZZ");  // 62 * 62 - 1
    EXPECT_EQ(encode(std::numeric_limits<std::uint64_t>::max()), "lYGhA16ahyf");
}

TEST(Base62, RejectsInvalidCodes) {
    EXPECT_FALSE(decode(""));
    EXPECT_FALSE(decode("ab-c"));
    EXPECT_FALSE(decode("lYGhA16ahyg"));  // max + 1: overflow
    EXPECT_FALSE(decode("zzzzzzzzzzzz"));
}

TEST(Base62, DecodeAcceptsLeadingZeros) {
    // ASSERT_*: stop this test at the first failure (the next line would crash
    // on an empty optional). EXPECT_*: record the failure and continue.
    auto v = decode("0010");
    ASSERT_TRUE(v.has_value());
    EXPECT_EQ(*v, 62u);
}

class Base62RoundTrip : public testing::TestWithParam<std::uint64_t> {};

TEST_P(Base62RoundTrip, DecodeInvertsEncode) {
    const std::uint64_t id = GetParam();
    EXPECT_EQ(decode(encode(id)), id) << "encoded as " << encode(id);  // extra context on failure
}

INSTANTIATE_TEST_SUITE_P(Boundaries, Base62RoundTrip,
                         testing::Values(0, 1, 61, 62, 63, 3843, 3844, 1ULL << 32, std::numeric_limits<std::uint64_t>::max()));
// Range(begin, end, step): 1, 738818, 1477635, ... below 62^4 (20 values).
INSTANTIATE_TEST_SUITE_P(Spread, Base62RoundTrip, testing::Range<std::uint64_t>(1, 62ULL * 62 * 62 * 62, 738817));
