/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "mmsencodebuffer_fuzzer.h"

#include "mms_encode_buffer.h"
#include "mms_decode_buffer.h"
#include "sms_constants_utils.h"
#include "securec.h"
#include "addsmstoken_fuzzer.h"

using namespace OHOS::Telephony;
namespace OHOS {
namespace {
// Gap kept when moving the cursor close to the end of the encode buffer
constexpr uint32_t NEAR_MAX_POSITION_GAP = 2;
// Buffer length used when exercising raw-buffer write failure paths
constexpr uint32_t WRITE_BUFFER_TEST_LEN = 10;

// Representative EncodeUintvar values covering 1/2/3/4-byte encodings
constexpr uint32_t UINTVAR_TINY_VALUE = 5;
constexpr uint32_t UINTVAR_SMALL_VALUE = 10;
constexpr uint32_t UINTVAR_TWO_BYTE_VALUE = 128;
constexpr uint32_t UINTVAR_THREE_BYTE_VALUE = 16384;
constexpr uint32_t UINTVAR_FOUR_BYTE_VALUE = 2097152;

// EncodeShortLength boundary values (short form accepts up to 30)
constexpr uint8_t SHORT_LENGTH_HALF_VALUE = 15;
constexpr uint8_t SHORT_LENGTH_MAX_SHORT_VALUE = 30;
constexpr uint8_t SHORT_LENGTH_MIN_LONG_VALUE = 31;
constexpr uint8_t SHORT_LENGTH_UINT8_MAX_VALUE = 255;
constexpr uint8_t SHORT_LENGTH_FAILURE_VALUE = 10;

// EncodeValueLength boundary values (short form <= 30, long form > 30)
constexpr uint32_t VALUE_LENGTH_SMALL_VALUE = 5;
constexpr uint32_t VALUE_LENGTH_TINY_VALUE = 3;
constexpr uint32_t VALUE_LENGTH_MAX_SHORT_VALUE = 30;
constexpr uint32_t VALUE_LENGTH_MIN_LONG_VALUE = 31;
constexpr uint32_t VALUE_LENGTH_MID_LONG_VALUE = 500;
constexpr uint32_t VALUE_LENGTH_LARGE_LONG_VALUE = 100000;
constexpr uint32_t VALUE_LENGTH_FAILURE_VALUE = 10;

// EncodeShortInteger boundary values
constexpr uint8_t SHORT_INTEGER_MAX_VALUE = 127;
constexpr uint8_t SHORT_INTEGER_HALF_VALUE = 64;
constexpr uint8_t SHORT_INTEGER_FAILURE_VALUE = 10;

// EncodeInteger boundary values (short form <= 127, long form > 127)
constexpr uint32_t INTEGER_HALF_VALUE = 64;
constexpr uint32_t INTEGER_MAX_SHORT_VALUE = 127;
constexpr uint32_t INTEGER_MIN_LONG_VALUE = 128;
constexpr uint32_t INTEGER_TYPICAL_VALUE = 100;
constexpr uint32_t INTEGER_MID_LONG_VALUE = 1000;

// EncodeLongInteger representative values
constexpr uint64_t LONG_INTEGER_TYPICAL_VALUE = 100;
constexpr uint64_t LONG_INTEGER_MID_VALUE = 1000;
constexpr uint64_t LONG_INTEGER_FAILURE_VALUE = 42;

// Maximum bytes of fuzz data converted into a test string
constexpr size_t FUZZ_STRING_MAX_LEN = 100;

void TestWriteByte(MmsEncodeBuffer &encodeBuffer)
{
    // WriteByte - basic write
    uint8_t byteVal = 0x41;
    encodeBuffer.WriteByte(byteVal);
    encodeBuffer.WriteByte(0x00);
    encodeBuffer.WriteByte(0xFF);

    // Move to max boundary to trigger failure
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.WriteByte(0x01);
}

void TestWriteBufferFromEncode(MmsEncodeBuffer &encodeBuffer)
{
    // WriteBuffer from another MmsEncodeBuffer
    MmsEncodeBuffer srcBuffer;
    srcBuffer.WriteByte(0x10);
    srcBuffer.WriteByte(0x20);
    srcBuffer.WriteByte(0x30);
    encodeBuffer.WriteBuffer(srcBuffer);

    // Test failure path by advancing position to near max
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE - NEAR_MAX_POSITION_GAP;
    MmsEncodeBuffer fullBuffer;
    fullBuffer.WriteByte(0xAA);
    fullBuffer.WriteByte(0xBB);
    fullBuffer.WriteByte(0xCC);
    encodeBuffer.WriteBuffer(fullBuffer);
}

void TestWriteBufferFromRaw(MmsEncodeBuffer &encodeBuffer, const uint8_t *data, size_t size)
{
    // WriteBuffer from raw data array
    std::unique_ptr<char[]> rawData = std::make_unique<char[]>(size);
    if (rawData != nullptr) {
        if (memcpy_s(rawData.get(), size, reinterpret_cast<const char *>(data), size) == EOK) {
            encodeBuffer.WriteBuffer(std::move(rawData), static_cast<uint32_t>(size));
        }
    }

    // Test failure: nullptr input
    std::unique_ptr<char[]> nullPtr;
    encodeBuffer.WriteBuffer(std::move(nullPtr), WRITE_BUFFER_TEST_LEN);

    // Test failure: zero length
    std::unique_ptr<char[]> zeroData = std::make_unique<char[]>(1);
    if (zeroData != nullptr) {
        encodeBuffer.curPosition_ = 0;
        encodeBuffer.WriteBuffer(std::move(zeroData), 0);
    }

    // Test failure: curPosition_ + length >= MMS_PDU_MAX_SIZE
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    std::unique_ptr<char[]> bigData = std::make_unique<char[]>(WRITE_BUFFER_TEST_LEN);
    if (bigData != nullptr) {
        size_t copyLen = (size < WRITE_BUFFER_TEST_LEN) ? size : WRITE_BUFFER_TEST_LEN;
        if (memcpy_s(bigData.get(), WRITE_BUFFER_TEST_LEN, reinterpret_cast<const char *>(data),
            copyLen) == EOK) {
            encodeBuffer.WriteBuffer(std::move(bigData), WRITE_BUFFER_TEST_LEN);
        }
    }
}

void TestEncodeUintvar(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeUintvar - variable-length integer encoding
    // value = 0 -> single byte 0x00
    encodeBuffer.EncodeUintvar(0);
    // Small value -> single byte
    encodeBuffer.EncodeUintvar(UINTVAR_SMALL_VALUE);
    // Medium value -> two bytes (≥128)
    encodeBuffer.EncodeUintvar(UINTVAR_TWO_BYTE_VALUE);
    // Larger value -> multiple bytes
    encodeBuffer.EncodeUintvar(UINTVAR_THREE_BYTE_VALUE);
    // Large value
    encodeBuffer.EncodeUintvar(UINTVAR_FOUR_BYTE_VALUE);
    // Maximum test
    encodeBuffer.EncodeUintvar(0xFFFFFFFF);
}

void TestEncodeShortLength(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeShortLength - success: value <= 30
    encodeBuffer.EncodeShortLength(0);
    encodeBuffer.EncodeShortLength(SHORT_LENGTH_HALF_VALUE);
    encodeBuffer.EncodeShortLength(SHORT_LENGTH_MAX_SHORT_VALUE);

    // Test failure: value > 30
    encodeBuffer.EncodeShortLength(SHORT_LENGTH_MIN_LONG_VALUE);
    encodeBuffer.EncodeShortLength(SHORT_LENGTH_UINT8_MAX_VALUE);
}

void TestEncodeValueLength(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeValueLength - short form: value <= 30
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_SMALL_VALUE);
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_MAX_SHORT_VALUE);

    // EncodeValueLength - long form: value > 30
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_MIN_LONG_VALUE);
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_MID_LONG_VALUE);
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_LARGE_LONG_VALUE);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeValueLength(VALUE_LENGTH_FAILURE_VALUE);
}

void TestEncodeOctet(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeOctet - just writes the byte
    encodeBuffer.EncodeOctet(0x00);
    encodeBuffer.EncodeOctet(0x80);
    encodeBuffer.EncodeOctet(0xFF);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeOctet(0x55);
}

void TestEncodeShortInteger(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeShortInteger - writes value | 0x80
    encodeBuffer.EncodeShortInteger(0);
    encodeBuffer.EncodeShortInteger(1);
    encodeBuffer.EncodeShortInteger(SHORT_INTEGER_MAX_VALUE);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeShortInteger(SHORT_INTEGER_FAILURE_VALUE);
}

void TestEncodeInteger(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeInteger - short form: value <= 127
    encodeBuffer.EncodeInteger(0);
    encodeBuffer.EncodeInteger(INTEGER_HALF_VALUE);
    encodeBuffer.EncodeInteger(INTEGER_MAX_SHORT_VALUE);

    // EncodeInteger - long form: value > 127
    encodeBuffer.EncodeInteger(INTEGER_MIN_LONG_VALUE);
    encodeBuffer.EncodeInteger(INTEGER_MID_LONG_VALUE);
    encodeBuffer.EncodeInteger(0xFFFFFFFF);
}

void TestEncodeLongInteger(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeLongInteger - value = 0 (special case, count = 1)
    encodeBuffer.EncodeLongInteger(0);
    // Small value (1 byte)
    encodeBuffer.EncodeLongInteger(1);
    encodeBuffer.EncodeLongInteger(LONG_INTEGER_TYPICAL_VALUE);
    // Multi-byte values
    encodeBuffer.EncodeLongInteger(0x100);
    encodeBuffer.EncodeLongInteger(0x10000);
    encodeBuffer.EncodeLongInteger(0x1000000);
    // Maximum
    encodeBuffer.EncodeLongInteger(0xFFFFFFFFFFFFFFFF);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeLongInteger(LONG_INTEGER_FAILURE_VALUE);
}

void TestEncodeText(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeText - empty string (fast return)
    encodeBuffer.EncodeText("");

    // EncodeText - normal ASCII text
    encodeBuffer.EncodeText("hello");

    // EncodeText - with high-byte char (> 0x7F), triggers quote byte (0x7F)
    std::string highByteStr;
    highByteStr.push_back(static_cast<char>(0x80));
    highByteStr += "test";
    encodeBuffer.EncodeText(highByteStr);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeText("fail");
}

void TestEncodeQuotedText(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeQuotedText - empty string (fast return)
    encodeBuffer.EncodeQuotedText("");

    // EncodeQuotedText - normal text, wraps with double quote
    encodeBuffer.EncodeQuotedText("sample");

    // EncodeQuotedText - with special characters
    encodeBuffer.EncodeQuotedText("test\"quote");

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeQuotedText("fail");
}

void TestEncodeTokenText(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeTokenText - empty string (fast return)
    encodeBuffer.EncodeTokenText("");

    // EncodeTokenText - valid token text
    encodeBuffer.EncodeTokenText("token123");

    // EncodeTokenText - with invalid token char (space), triggers failure
    encodeBuffer.EncodeTokenText("invalid token");

    // EncodeTokenText - with special tokens
    encodeBuffer.EncodeTokenText("abc-def_123");

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeTokenText("tok");
}

void TestEncodeBufferFullFailurePaths()
{
    // Force buffer-full condition for every encoder
    MmsEncodeBuffer fullBuffer;
    fullBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    fullBuffer.EncodeUintvar(1);
    fullBuffer.EncodeShortLength(SHORT_LENGTH_FAILURE_VALUE);
    fullBuffer.EncodeValueLength(VALUE_LENGTH_SMALL_VALUE);
    fullBuffer.EncodeOctet(0xFF);
    fullBuffer.EncodeShortInteger(SHORT_INTEGER_HALF_VALUE);
    fullBuffer.EncodeInteger(INTEGER_TYPICAL_VALUE);
    fullBuffer.EncodeLongInteger(LONG_INTEGER_MID_VALUE);
    fullBuffer.EncodeText("x");
    fullBuffer.EncodeQuotedText("x");
    fullBuffer.EncodeTokenText("x");
    fullBuffer.WriteByte(0x01);
}

void TestEncodeFreshBufferEdgeCases()
{
    // Exercise every encoder on a fresh, empty buffer
    MmsEncodeBuffer emptyBuffer;
    emptyBuffer.WriteByte(0x01);
    emptyBuffer.EncodeUintvar(UINTVAR_TINY_VALUE);
    emptyBuffer.EncodeShortLength(SHORT_LENGTH_FAILURE_VALUE);
    emptyBuffer.EncodeValueLength(VALUE_LENGTH_TINY_VALUE);
    emptyBuffer.EncodeOctet(0xFF);
    emptyBuffer.EncodeShortInteger(SHORT_INTEGER_HALF_VALUE);
    emptyBuffer.EncodeInteger(INTEGER_TYPICAL_VALUE);
    emptyBuffer.EncodeLongInteger(LONG_INTEGER_MID_VALUE);
    emptyBuffer.EncodeText("");
    emptyBuffer.EncodeQuotedText("");
    emptyBuffer.EncodeTokenText("");
}

void TestEncodeFuzzDerivedValues(const uint8_t *data, size_t size)
{
    // Test with fuzz-derived values to hit various branches
    MmsEncodeBuffer fuzzBuffer;
    if (size >= sizeof(uint32_t)) {
        uint32_t intVal = 0;
        if (memcpy_s(&intVal, sizeof(intVal), data, sizeof(intVal)) == EOK) {
            fuzzBuffer.EncodeUintvar(intVal);
            fuzzBuffer.EncodeValueLength(intVal);
            fuzzBuffer.EncodeInteger(intVal);
        }
    }
    if (size >= sizeof(uint64_t)) {
        uint64_t longVal = 0;
        if (memcpy_s(&longVal, sizeof(longVal), data, sizeof(longVal)) == EOK) {
            fuzzBuffer.EncodeLongInteger(longVal);
        }
    }

    if (size > 0) {
        size_t strLen = (size > FUZZ_STRING_MAX_LEN) ? FUZZ_STRING_MAX_LEN : size;
        std::string fuzzStr(reinterpret_cast<const char *>(data), strLen);
        fuzzBuffer.EncodeText(fuzzStr);
        fuzzBuffer.EncodeQuotedText(fuzzStr);
        fuzzBuffer.EncodeTokenText(fuzzStr);
    }
}

void DoSomethingInterestingWithMyAPI(const uint8_t *data, size_t size)
{
    if (data == nullptr || size == 0) {
        return;
    }

    MmsEncodeBuffer encodeBuffer;

    // ===== Success-path tests: buffer starts empty, all writes succeed =====
    TestEncodeUintvar(encodeBuffer);
    TestEncodeShortLength(encodeBuffer);
    TestEncodeValueLength(encodeBuffer);
    TestEncodeOctet(encodeBuffer);
    TestEncodeShortInteger(encodeBuffer);
    TestEncodeInteger(encodeBuffer);
    TestEncodeLongInteger(encodeBuffer);
    TestEncodeText(encodeBuffer);
    TestEncodeQuotedText(encodeBuffer);
    TestEncodeTokenText(encodeBuffer);

    // Test WriteByte
    encodeBuffer.curPosition_ = 0;
    TestWriteByte(encodeBuffer);

    // Test WriteBuffer variants
    encodeBuffer.curPosition_ = 0;
    TestWriteBufferFromEncode(encodeBuffer);

    encodeBuffer.curPosition_ = 0;
    TestWriteBufferFromRaw(encodeBuffer, data, size);

    // Test base class methods
    encodeBuffer.GetCurPosition();
    encodeBuffer.GetSize();
    std::unique_ptr<char[]> readResult = encodeBuffer.ReadDataBuffer(0, encodeBuffer.GetCurPosition());
    if (readResult != nullptr) {
        readResult.reset();
    }

    // ===== Failure-path tests: force buffer-full condition =====
    TestEncodeBufferFullFailurePaths();

    // ===== Edge-case tests: fresh buffers =====
    TestEncodeFreshBufferEdgeCases();

    // ===== Fuzz-derived values =====
    TestEncodeFuzzDerivedValues(data, size);
}
} // namespace
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* Run your code on data */
    OHOS::AddSmsTokenFuzzer token;
    OHOS::DoSomethingInterestingWithMyAPI(data, size);
    return 0;
}
