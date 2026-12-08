#include "libquickps/canvas/base64.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace {

TEST(Base64Test, Rfc4648EncodeVectors) {
  struct Vector {
    const char* input;
    const char* expected;
  };
  constexpr Vector kVectors[] = {
      {"", ""},
      {"f", "Zg=="},
      {"fo", "Zm8="},
      {"foo", "Zm9v"},
      {"foob", "Zm9vYg=="},
      {"fooba", "Zm9vYmE="},
      {"foobar", "Zm9vYmFy"},
  };

  for (const auto& v : kVectors) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(v.input);
    const size_t len = std::strlen(v.input);
    EXPECT_EQ(qps::Base64EncodedLen(len), std::strlen(v.expected));

    qps::Base64Text encoded;
    ASSERT_EQ(qps::Base64Encode(bytes, len, encoded), qps::kOk);
    ASSERT_TRUE(encoded.ok());
    EXPECT_EQ(encoded.size(), std::strlen(v.expected));
    EXPECT_STREQ(encoded.c_str(), v.expected);
  }
}

TEST(Base64Test, Rfc4648DecodeVectors) {
  qps::Base64Bytes empty_decoded;
  EXPECT_EQ(qps::Base64Decode("", 0, empty_decoded), qps::kErrInvalidArg);
  EXPECT_FALSE(empty_decoded.ok());

  struct Vector {
    const char* encoded;
    const char* expected;
  };
  constexpr Vector kVectors[] = {
      {"Zg==", "f"},        {"Zm8=", "fo"},        {"Zm9v", "foo"},
      {"Zm9vYg==", "foob"}, {"Zm9vYmE=", "fooba"}, {"Zm9vYmFy", "foobar"},
  };

  for (const auto& v : kVectors) {
    qps::Base64Bytes decoded;
    ASSERT_EQ(qps::Base64Decode(v.encoded, std::strlen(v.encoded), decoded),
              qps::kOk);
    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.size(), std::strlen(v.expected));
    std::string s(reinterpret_cast<const char*>(decoded.data()),
                  decoded.size());
    EXPECT_EQ(s, v.expected);
  }
}

TEST(Base64Test, AllByteValuesRoundtrip) {
  std::vector<uint8_t> raw(256);
  for (size_t i = 0; i < raw.size(); ++i) {
    raw[i] = static_cast<uint8_t>(i);
  }

  qps::Base64Text encoded;
  ASSERT_EQ(qps::Base64Encode(raw.data(), raw.size(), encoded), qps::kOk);
  ASSERT_TRUE(encoded.ok());

  qps::Base64Bytes decoded;
  ASSERT_EQ(qps::Base64Decode(encoded.c_str(), encoded.size(), decoded),
            qps::kOk);
  ASSERT_EQ(decoded.size(), raw.size());
  const uint8_t* decoded_data = decoded.data();
  ASSERT_NE(decoded_data, nullptr);
  EXPECT_EQ(std::memcmp(decoded_data, raw.data(), raw.size()), 0);
}

TEST(Base64Test, BufferCapacityAndOverflow) {
  EXPECT_EQ(qps::Base64EncodedLen(std::numeric_limits<size_t>::max()), 0U);

  const uint8_t data[] = {'a', 'b', 'c'};
  char tiny[4] = {};
  EXPECT_EQ(qps::Base64EncodeBuf(data, sizeof(data), tiny, sizeof(tiny)), 0U);

  char exact[5] = {};
  EXPECT_EQ(qps::Base64EncodeBuf(data, sizeof(data), exact, sizeof(exact)), 4U);
  EXPECT_STREQ(exact, "YWJj");

  uint8_t out[2] = {};
  EXPECT_EQ(qps::Base64DecodeBuf("YWJj", 4, out, sizeof(out)), 2U);
  EXPECT_EQ(out[0], 'a');
  EXPECT_EQ(out[1], 'b');
}

TEST(Base64Test, RaiiGuardsResetAndSwap) {
  qps::Base64Text a;
  qps::Base64Text b;
  const uint8_t hi[] = {'h', 'i'};
  ASSERT_EQ(qps::Base64Encode(hi, sizeof(hi), a), qps::kOk);
  ASSERT_TRUE(a.ok());
  EXPECT_EQ(a[0], 'a');

  // Self-reset must be safe.
  a.reset(a.data(), a.size());
  ASSERT_TRUE(a.ok());
  EXPECT_STREQ(a.c_str(), "aGk=");

  a.swap(b);
  EXPECT_FALSE(a.ok());
  ASSERT_TRUE(b.ok());
  EXPECT_STREQ(b.c_str(), "aGk=");
  b.reset();
  EXPECT_FALSE(b.ok());

  qps::Base64Bytes x;
  qps::Base64Bytes y;
  ASSERT_EQ(qps::Base64Decode("aGk=", 4, x), qps::kOk);
  ASSERT_TRUE(x.ok());
  EXPECT_EQ(x[0], 'h');
  x.reset(x.data(), x.size());
  x.swap(y);
  EXPECT_FALSE(x.ok());
  ASSERT_TRUE(y.ok());
  EXPECT_EQ(y.size(), 2U);
  y.reset();
  EXPECT_FALSE(y.ok());
}

}  // namespace
