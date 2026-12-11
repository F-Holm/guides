// Fixtures, gMock mocks, and a death test.
#include <cstdint>
#include <string>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "shorty/shortener.hpp"

using namespace shorty;
using testing::_;
using testing::InSequence;
using testing::NiceMock;
using testing::Return;
using testing::StrictMock;

namespace {

// A mock implements the interface with methods whose behavior and expected
// calls each test declares with EXPECT_CALL / ON_CALL.
class MockStore : public Store {
public:
    MOCK_METHOD(bool, put_if_absent, (const std::string &key, const std::string &value), (override));
    MOCK_METHOD(std::optional<std::string>, get, (const std::string &key), (const, override));
};

// A fixture: SetUp-style members shared by every TEST_F of the suite. Each
// test gets a fresh instance.
class ShortenerWithMemoryStore : public testing::Test {
protected:
    MemoryStore store;
    std::uint64_t next = 62;
    Shortener shortener{store, [this] { return next++; }};
};

} // namespace

TEST_F(ShortenerWithMemoryStore, ShortensAndResolves) {
    auto a = shortener.shorten("http://Example.org/page");
    auto b = shortener.shorten("https://example.org:8443/");
    ASSERT_TRUE(a && b);
    EXPECT_EQ(*a, "10");
    EXPECT_EQ(*b, "11");
    EXPECT_EQ(shortener.resolve("10"), "http://example.org/page");  // canonical form
    EXPECT_EQ(shortener.resolve("11"), "https://example.org:8443/");
}

TEST_F(ShortenerWithMemoryStore, UnknownAndInvalidCodes) {
    EXPECT_EQ(shortener.resolve("zz"), std::nullopt);
    EXPECT_EQ(shortener.resolve("not valid!"), std::nullopt);
}

TEST_F(ShortenerWithMemoryStore, RejectsBadUrlsWithoutUsingAnId) {
    EXPECT_EQ(shortener.shorten("ftp://x").error(), "unsupported scheme 'ftp'");
    EXPECT_EQ(next, 62u);
}

TEST(ShortenerWithMock, RetriesOnCollision) {
    StrictMock<MockStore> store;  // strict: any call not expected fails the test
    std::vector<std::uint64_t> ids{1, 2, 3};
    std::size_t i = 0;
    Shortener s(store, [&] { return ids[i++]; });
    {
        InSequence order;  // the expectations below must happen in this order
        EXPECT_CALL(store, put_if_absent("1", "http://a.com/")).WillOnce(Return(false));
        EXPECT_CALL(store, put_if_absent("2", "http://a.com/")).WillOnce(Return(true));
    }
    EXPECT_EQ(s.shorten("http://a.com"), "2");
}

TEST(ShortenerWithMock, GivesUpAfterMaxAttempts) {
    StrictMock<MockStore> store;
    std::uint64_t id = 0;
    Shortener s(store, [&] { return id++; });
    EXPECT_CALL(store, put_if_absent(_, _)).Times(Shortener::max_attempts).WillRepeatedly(Return(false));
    EXPECT_EQ(s.shorten("http://a.com").error(), "could not allocate a code");
}

TEST(ShortenerWithMock, InvalidCodesNeverReachTheStore) {
    StrictMock<MockStore> store;
    Shortener s(store, [] { return std::uint64_t{0}; });
    EXPECT_CALL(store, get(_)).Times(0);
    EXPECT_EQ(s.resolve("bad code"), std::nullopt);
    EXPECT_EQ(s.resolve(""), std::nullopt);
}

TEST(ShortenerWithMock, ResolveForwardsValidCodes) {
    NiceMock<MockStore> store;  // nice: unexpected calls are allowed, with default results
    ON_CALL(store, get("abc")).WillByDefault(Return("http://a.com/"));
    Shortener s(store, [] { return std::uint64_t{0}; });
    EXPECT_EQ(s.resolve("abc"), "http://a.com/");
    EXPECT_EQ(s.resolve("abd"), std::nullopt);  // default: an empty optional
}

// Death tests run the statement in a child process, and check that it dies
// with a message matching the regular expression on stderr. By convention
// their suite name ends in DeathTest, so that they run first.
TEST(ShortenerDeathTest, AbortsWithoutAnIdGenerator) {
    MemoryStore store;
    EXPECT_DEATH(Shortener(store, nullptr), "next_id is empty");
}
