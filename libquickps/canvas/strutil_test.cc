#include "libquickps/canvas/strutil.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

namespace {

qps::StringView Sv(const char* s) {
  return qps::MakeStringView(s, std::strlen(s));
}

TEST(StrutilTest, CharPredicatesAndCase) {
  EXPECT_TRUE(qps::IsCssSpace(' '));
  EXPECT_TRUE(qps::IsCssSpace('\t'));
  EXPECT_TRUE(qps::IsCssSpace('\n'));
  EXPECT_TRUE(qps::IsCssSpace('\r'));
  EXPECT_TRUE(qps::IsCssSpace('\f'));
  EXPECT_FALSE(qps::IsCssSpace('a'));

  EXPECT_EQ(qps::ToLowerAscii('A'), 'a');
  EXPECT_EQ(qps::ToLowerAscii('Z'), 'z');
  EXPECT_EQ(qps::ToLowerAscii('m'), 'm');
  EXPECT_EQ(qps::ToLowerAscii('5'), '5');

  EXPECT_TRUE(qps::IsAsciiAlnum('a'));
  EXPECT_TRUE(qps::IsAsciiAlnum('Z'));
  EXPECT_TRUE(qps::IsAsciiAlnum('0'));
  EXPECT_FALSE(qps::IsAsciiAlnum('-'));
}

TEST(StrutilTest, TrimEqualsIgnoreCaseAndFindChar) {
  qps::StringView trimmed = qps::Trim(Sv(" \t\nHello World\r\f "));
  EXPECT_EQ(std::string(trimmed.data, trimmed.len), "Hello World");

  qps::StringView empty = qps::Trim(Sv("   \t  "));
  EXPECT_EQ(empty.len, 0U);

  EXPECT_TRUE(qps::EqualsIgnoreCase(Sv("HeLLo"), "hello"));
  EXPECT_FALSE(qps::EqualsIgnoreCase(Sv("HeLLo"), "hell"));
  EXPECT_FALSE(qps::EqualsIgnoreCase(Sv("hell"), "hello"));

  EXPECT_EQ(qps::FindChar(Sv("abc/def"), '/'), 3U);
  EXPECT_EQ(qps::FindChar(Sv("abcdef"), '/'), static_cast<size_t>(-1));
}

TEST(StrutilTest, FiniteChecks) {
  EXPECT_TRUE(qps::IsFiniteDouble(0.0));
  EXPECT_TRUE(qps::IsFiniteDouble(-42.5));
  EXPECT_FALSE(qps::IsFiniteDouble(std::numeric_limits<double>::infinity()));
  EXPECT_FALSE(qps::IsFiniteDouble(-std::numeric_limits<double>::infinity()));
  EXPECT_FALSE(qps::IsFiniteDouble(std::numeric_limits<double>::quiet_NaN()));

  EXPECT_TRUE(qps::IsFiniteFloat(1.5f));
  EXPECT_FALSE(qps::IsFiniteFloat(std::numeric_limits<float>::infinity()));
  EXPECT_FALSE(qps::IsFiniteFloat(std::numeric_limits<float>::quiet_NaN()));
}

TEST(StrutilTest, ParseDoublePrefix) {
  double val = 0.0;
  size_t consumed = 0;

  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("123.45px"), val, consumed));
  EXPECT_DOUBLE_EQ(val, 123.45);
  EXPECT_EQ(consumed, 6U);

  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("-.5em"), val, consumed));
  EXPECT_DOUBLE_EQ(val, -0.5);
  EXPECT_EQ(consumed, 3U);

  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("+1.5e2!"), val, consumed));
  EXPECT_DOUBLE_EQ(val, 150.0);
  EXPECT_EQ(consumed, 6U);

  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("25E-2"), val, consumed));
  EXPECT_DOUBLE_EQ(val, 0.25);
  EXPECT_EQ(consumed, 5U);

  // Incomplete exponent stops before 'e'.
  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("12em"), val, consumed));
  EXPECT_DOUBLE_EQ(val, 12.0);
  EXPECT_EQ(consumed, 2U);

  // Huge negative exponent underflows to 0.
  ASSERT_TRUE(qps::ParseDoublePrefix(Sv("1e-400"), val, consumed));
  EXPECT_DOUBLE_EQ(val, 0.0);

  // Invalid / overflow inputs.
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv(""), val, consumed));
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv("++1"), val, consumed));
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv("--1"), val, consumed));
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv("."), val, consumed));
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv("abc"), val, consumed));
  EXPECT_FALSE(qps::ParseDoublePrefix(Sv("1e400"), val, consumed));
}

TEST(StrutilTest, ParseU32Exact) {
  uint32_t v = 0;
  ASSERT_TRUE(qps::ParseU32Exact(Sv("0"), v));
  EXPECT_EQ(v, 0U);

  ASSERT_TRUE(qps::ParseU32Exact(Sv("4294967295"), v));
  EXPECT_EQ(v, UINT32_MAX);

  EXPECT_FALSE(qps::ParseU32Exact(Sv(""), v));
  EXPECT_FALSE(qps::ParseU32Exact(Sv("4294967296"), v));
  EXPECT_FALSE(qps::ParseU32Exact(Sv("-1"), v));
  EXPECT_FALSE(qps::ParseU32Exact(Sv("12px"), v));
}

}  // namespace
