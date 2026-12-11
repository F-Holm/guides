// Table-driven tests with parameters that are structs, and matchers.
#include <ostream>
#include <string>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "shorty/url.hpp"

using shorty::parse_url;
using testing::HasSubstr;
using testing::StartsWith;

namespace {

struct Good {
    const char *input;
    const char *canonical;
    std::uint16_t port;
};
// Lets GoogleTest print the parameter in failure messages.
std::ostream &operator<<(std::ostream &os, const Good &g) { return os << g.input; }

struct Bad {
    const char *input;
    const char *error;
};
std::ostream &operator<<(std::ostream &os, const Bad &b) { return os << b.input; }

} // namespace

class ValidUrl : public testing::TestWithParam<Good> {};

TEST_P(ValidUrl, ParsesAndCanonicalizes) {
    auto url = parse_url(GetParam().input);
    ASSERT_TRUE(url) << url.error();
    EXPECT_EQ(url->port, GetParam().port);
    EXPECT_EQ(shorty::to_string(*url), GetParam().canonical);
}

INSTANTIATE_TEST_SUITE_P(Url, ValidUrl,
                         testing::Values(Good{"http://example.org", "http://example.org/", 80},
                                         Good{"HTTPS://Example.ORG/a/B", "https://example.org/a/B", 443},
                                         Good{"http://example.org:80/x", "http://example.org/x", 80},
                                         Good{"https://example.org:8443/", "https://example.org:8443/", 8443},
                                         Good{"http://10.0.0.1:65535", "http://10.0.0.1:65535/", 65535}));

class InvalidUrl : public testing::TestWithParam<Bad> {};

TEST_P(InvalidUrl, ExplainsTheProblem) {
    auto url = parse_url(GetParam().input);
    ASSERT_FALSE(url);
    EXPECT_THAT(url.error(), HasSubstr(GetParam().error));
}

INSTANTIATE_TEST_SUITE_P(Url, InvalidUrl,
                         testing::Values(Bad{"example.org", "missing scheme"}, Bad{"ftp://example.org", "unsupported scheme 'ftp'"},
                                         Bad{"http://", "bad host ''"}, Bad{"http://exa mple.org", "bad host"},
                                         Bad{"http://example.org:", "bad port ''"}, Bad{"http://example.org:0", "bad port '0'"},
                                         Bad{"http://example.org:70000", "bad port"}, Bad{"http://example.org:8o", "bad port '8o'"},
                                         Bad{"http://example.org/a b", "whitespace"}));

TEST(Url, EqualityIgnoresCase) {
    EXPECT_EQ(parse_url("http://A.com/x"), parse_url("http://a.com:80/x"));
    EXPECT_THAT(shorty::to_string(*parse_url("https://a.com")), StartsWith("https://"));
}
