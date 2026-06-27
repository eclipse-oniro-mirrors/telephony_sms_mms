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

#define private public
#define protected public
#include "mms_encode_buffer.h"
#include "mms_decode_buffer.h"
#include "sms_constants_utils.h"
#include "securec.h"
#include "addsmstoken_fuzzer.h"

using namespace OHOS::Telephony;
namespace OHOS {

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
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE - 2;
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
    encodeBuffer.WriteBuffer(std::move(nullPtr), 10);

    // Test failure: zero length
    std::unique_ptr<char[]> zeroData = std::make_unique<char[]>(1);
    if (zeroData != nullptr) {
        encodeBuffer.curPosition_ = 0;
        encodeBuffer.WriteBuffer(std::move(zeroData), 0);
    }

    // Test failure: curPosition_ + length >= MMS_PDU_MAX_SIZE
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    std::unique_ptr<char[]> bigData = std::make_unique<char[]>(10);
    if (bigData != nullptr) {
        if (memcpy_s(bigData.get(), 10, reinterpret_cast<const char *>(data), size < 10 ? size : 10) == EOK) {
            encodeBuffer.WriteBuffer(std::move(bigData), 10);
        }
    }
}

void TestEncodeUintvar(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeUintvar - variable-length integer encoding
    // value = 0 -> single byte 0x00
    encodeBuffer.EncodeUintvar(0);
    // Small value -> single byte
    encodeBuffer.EncodeUintvar(10);
    // Medium value -> two bytes (≥128)
    encodeBuffer.EncodeUintvar(128);
    // Larger value -> multiple bytes
    encodeBuffer.EncodeUintvar(16384);
    // Large value
    encodeBuffer.EncodeUintvar(2097152);
    // Maximum test
    encodeBuffer.EncodeUintvar(0xFFFFFFFF);
}

void TestEncodeShortLength(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeShortLength - success: value <= 30
    encodeBuffer.EncodeShortLength(0);
    encodeBuffer.EncodeShortLength(15);
    encodeBuffer.EncodeShortLength(30);

    // Test failure: value > 30
    encodeBuffer.EncodeShortLength(31);
    encodeBuffer.EncodeShortLength(255);
}

void TestEncodeValueLength(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeValueLength - short form: value <= 30
    encodeBuffer.EncodeValueLength(5);
    encodeBuffer.EncodeValueLength(30);

    // EncodeValueLength - long form: value > 30
    encodeBuffer.EncodeValueLength(31);
    encodeBuffer.EncodeValueLength(500);
    encodeBuffer.EncodeValueLength(100000);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeValueLength(10);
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
    encodeBuffer.EncodeShortInteger(127);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeShortInteger(10);
}

void TestEncodeInteger(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeInteger - short form: value <= 127
    encodeBuffer.EncodeInteger(0);
    encodeBuffer.EncodeInteger(64);
    encodeBuffer.EncodeInteger(127);

    // EncodeInteger - long form: value > 127
    encodeBuffer.EncodeInteger(128);
    encodeBuffer.EncodeInteger(1000);
    encodeBuffer.EncodeInteger(0xFFFFFFFF);
}

void TestEncodeLongInteger(MmsEncodeBuffer &encodeBuffer)
{
    // EncodeLongInteger - value = 0 (special case, count = 1)
    encodeBuffer.EncodeLongInteger(0);
    // Small value (1 byte)
    encodeBuffer.EncodeLongInteger(1);
    encodeBuffer.EncodeLongInteger(100);
    // Multi-byte values
    encodeBuffer.EncodeLongInteger(0x100);
    encodeBuffer.EncodeLongInteger(0x10000);
    encodeBuffer.EncodeLongInteger(0x1000000);
    // Maximum
    encodeBuffer.EncodeLongInteger(0xFFFFFFFFFFFFFFFF);

    // Test failure: buffer full
    encodeBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
    encodeBuffer.EncodeLongInteger(42);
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
    {
        MmsEncodeBuffer fullBuffer;
        fullBuffer.curPosition_ = MMS_PDU_MAX_SIZE;
        fullBuffer.EncodeUintvar(1);
        fullBuffer.EncodeShortLength(10);
        fullBuffer.EncodeValueLength(5);
        fullBuffer.EncodeOctet(0xFF);
        fullBuffer.EncodeShortInteger(64);
        fullBuffer.EncodeInteger(100);
        fullBuffer.EncodeLongInteger(1000);
        fullBuffer.EncodeText("x");
        fullBuffer.EncodeQuotedText("x");
        fullBuffer.EncodeTokenText("x");
        fullBuffer.WriteByte(0x01);
    }

    // ===== Edge-case tests: fresh buffers =====
    MmsEncodeBuffer emptyBuffer;
    emptyBuffer.WriteByte(0x01);
    emptyBuffer.EncodeUintvar(5);
    emptyBuffer.EncodeShortLength(10);
    emptyBuffer.EncodeValueLength(3);
    emptyBuffer.EncodeOctet(0xFF);
    emptyBuffer.EncodeShortInteger(64);
    emptyBuffer.EncodeInteger(100);
    emptyBuffer.EncodeLongInteger(1000);
    emptyBuffer.EncodeText("");
    emptyBuffer.EncodeQuotedText("");
    emptyBuffer.EncodeTokenText("");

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
        std::string fuzzStr(reinterpret_cast<const char *>(data), (size > 100) ? 100 : size);
        fuzzBuffer.EncodeText(fuzzStr);
        fuzzBuffer.EncodeQuotedText(fuzzStr);
        fuzzBuffer.EncodeTokenText(fuzzStr);
    }
}
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* Run your code on data */
    OHOS::AddSmsTokenFuzzer token;
    OHOS::DoSomethingInterestingWithMyAPI(data, size);
    return 0;
}
