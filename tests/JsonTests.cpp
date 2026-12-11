// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "json/Json.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

TEST(JsonNumberIsReadWhole)
{
    const Json reply = Json::Parse("{\"interval\": 5, \"large\": 8589934592, \"text\": \"x\"}");
    CHECK_EQUAL(std::int64_t{5}, reply["interval"].Int64());
    CHECK_EQUAL(std::int64_t{8589934592}, reply["large"].Int64());
    // Neither a missing member nor a text that is no number gives one.
    CHECK_EQUAL(std::int64_t{0}, reply["missing"].Int64());
    CHECK_EQUAL(std::int64_t{0}, reply["text"].Int64());
}

TEST(JsonIsEmptyWithoutMembersOrElements)
{
    CHECK(Json().IsEmpty());
    CHECK(Json::Parse("[]").IsEmpty());
    CHECK(Json::Parse("{}")["missing"].IsEmpty());
    CHECK(!Json::Parse("{\"a\": 1}").IsEmpty());
    CHECK(!Json::Parse("[1]").IsEmpty());
}

TEST(JsonFileIsLoadedOrEmpty)
{
    char path[] = "/tmp/json-test-XXXXXX";
    const int descriptor = mkstemp(path);
    CHECK(descriptor >= 0);
    const std::string text = "{\"a\": \"b\"}";
    CHECK(write(descriptor, text.data(), text.size()) == static_cast<ssize_t>(text.size()));
    close(descriptor);
    CHECK_EQUAL(std::string("b"), Json::Load(path)["a"].Str());
    std::remove(path);
    // A missing file is an empty object.
    CHECK(Json::Load(path).IsEmpty());
}
