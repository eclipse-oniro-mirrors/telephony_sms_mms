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

#include "mmsdecodebuffer_fuzzer.h"

#include "mms_decode_buffer.h"
#include "sms_constants_utils.h"
#include "securec.h"
#include "addsmstoken_fuzzer.h"

using namespace OHOS::Telephony;
namespace OHOS {
namespace {
// Pointer offsets used by the pointer-management failure paths
constexpr uint32_t POINTER_OVERFLOW_OFFSET = 100;
constexpr uint32_t POINTER_MARK_POSITION = 5;
constexpr uint32_t POINTER_TEST_OFFSET = 10;

// Read length requested against the empty buffer
constexpr uint32_t EMPTY_BUFFER_READ_LEN = 10;

// Maximum number of fuzz bytes passed to the CharIsToken loop
constexpr size_t CHAR_TOKEN_CHECK_MAX_LEN = 128;

void TestReadDataBuffer(MmsDecodeBuffer &decodeBuffer, uint32_t dataSize)
{
    // Test ReadDataBuffer single param overload
    std::unique_ptr<char[]> result = decodeBuffer.ReadDataBuffer(dataSize);
    if (result != nullptr) {
        result.reset();
    }

    // Test ReadDataBuffer with offset and length
    result = decodeBuffer.ReadDataBuffer(0, dataSize);
    if (result != nullptr) {
        result.reset();
    }

    // Test ReadDataBuffer with invalid offset (boundary)
    result = decodeBuffer.ReadDataBuffer(dataSize + 1, dataSize);
    if (result != nullptr) {
        result.reset();
    }

    // Test ReadDataBuffer with zero length
    result = decodeBuffer.ReadDataBuffer(0, 0);
    if (result != nullptr) {
        result.reset();
    }
}

void TestPeekAndGetOneByte(MmsDecodeBuffer &decodeBuffer, uint32_t dataSize)
{
    uint8_t byteVal = 0;
    // PeekOneByte - should succeed when position < size
    decodeBuffer.PeekOneByte(byteVal);

    // GetOneByte - should succeed
    decodeBuffer.GetOneByte(byteVal);

    // Move past end to test failure paths
    decodeBuffer.curPosition_ = dataSize;
    decodeBuffer.PeekOneByte(byteVal);
    decodeBuffer.GetOneByte(byteVal);

    // Move to a position within buffer
    if (dataSize > 0) {
        decodeBuffer.curPosition_ = dataSize - 1;
        decodeBuffer.PeekOneByte(byteVal);
        decodeBuffer.GetOneByte(byteVal);
    }
}

void TestPointerManagement(MmsDecodeBuffer &decodeBuffer, uint32_t dataSize)
{
    uint32_t offset = (dataSize > 0) ? (dataSize - 1) : 0;

    // Test IncreasePointer success path
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.IncreasePointer(offset);

    // Test IncreasePointer failure path (offset too large)
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.IncreasePointer(dataSize + POINTER_OVERFLOW_OFFSET);

    // Test DecreasePointer success path
    decodeBuffer.curPosition_ = offset;
    decodeBuffer.DecreasePointer(offset > 0 ? offset - 1 : 0);

    // Test DecreasePointer failure path (offset > curPosition_)
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecreasePointer(1);

    // Test MarkPosition and UnMarkPosition
    decodeBuffer.curPosition_ = POINTER_MARK_POSITION;
    decodeBuffer.savePosition_ = 0;
    decodeBuffer.MarkPosition();
    decodeBuffer.curPosition_ = POINTER_TEST_OFFSET;
    decodeBuffer.UnMarkPosition();
}

void TestDecodeUintvar(MmsDecodeBuffer &decodeBuffer, const uint8_t *data, size_t size)
{
    uint32_t uintVar = 0;
    uint32_t count = 0;

    // Write specific test data for uintvar decode:
    // Single-byte uintvar (highest bit 0)
    // Multi-byte uintvar (first byte has highest bit 1, last has 0)
    // Call with existing buffer data - libFuzzer will mutate data to hit branches
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeUintvar(uintVar, count);

    // Test with empty buffer (failure path)
    MmsDecodeBuffer emptyBuffer;
    emptyBuffer.DecodeUintvar(uintVar, count);
}

void TestDecodeShortLength(MmsDecodeBuffer &decodeBuffer)
{
    uint8_t sValueLength = 0;

    // Test with buffer data - success when byte <= 30, failure otherwise
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeShortLength(sValueLength);

    // Test with empty buffer (failure path - GetOneByte fails)
    MmsDecodeBuffer emptyBuffer;
    emptyBuffer.DecodeShortLength(sValueLength);
}

void TestDecodeValueLength(MmsDecodeBuffer &decodeBuffer)
{
    uint32_t valueLength = 0;
    uint32_t length = 0;

    // Test DecodeValueLength
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeValueLength(valueLength);

    // Test DecodeValueLengthReturnLen
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeValueLengthReturnLen(valueLength, length);

    // Test with empty buffer (failure path)
    MmsDecodeBuffer emptyBuffer;
    emptyBuffer.DecodeValueLength(valueLength);
    emptyBuffer.DecodeValueLengthReturnLen(valueLength, length);
}

void TestDecodeText(MmsDecodeBuffer &decodeBuffer)
{
    std::string str;
    uint32_t len = 0;

    // Test DecodeText
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeText(str, len);

    // Test DecodeTokenText
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeTokenText(str, len);

    // Test DecodeQuotedText
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeQuotedText(str, len);

    // Test with empty buffer (failure paths)
    MmsDecodeBuffer emptyBuffer;
    emptyBuffer.DecodeText(str, len);
    emptyBuffer.DecodeTokenText(str, len);
    emptyBuffer.DecodeQuotedText(str, len);
}

void TestDecodeIntegers(MmsDecodeBuffer &decodeBuffer)
{
    uint8_t sInteger = 0;
    uint64_t lInteger = 0;

    // Test DecodeShortInteger
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeShortInteger(sInteger);

    // Test DecodeLongInteger
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeLongInteger(lInteger);

    // Test DecodeInteger
    decodeBuffer.curPosition_ = 0;
    decodeBuffer.DecodeInteger(lInteger);

    // Test with empty buffer (failure paths)
    MmsDecodeBuffer emptyBuffer;
    emptyBuffer.DecodeShortInteger(sInteger);
    emptyBuffer.DecodeLongInteger(lInteger);
    emptyBuffer.DecodeInteger(lInteger);
}

void TestTypeDetectMethods(MmsDecodeBuffer &decodeBuffer)
{
    // Test DecodeIsString - peek, check if 0x20 <= byte <= 0x7F
    decodeBuffer.DecodeIsString();

    // Test DecodeIsShortInt - peek, check if byte > 0x7F
    decodeBuffer.DecodeIsShortInt();

    // Test DecodeIsValueLength - peek, check if byte <= 0x1F
    decodeBuffer.DecodeIsValueLength();
}

void TestCharIsTokenStatic(const uint8_t *data, size_t size)
{
    // CharIsToken is static - exercises all character categories
    // Token chars (33-126, excl specials) -> true
    // Non-token chars -> false
    // Special chars ( " ( ) , / : ; < = > ? @ [ \ ] { } ) -> false
    size_t loopCount = (size > CHAR_TOKEN_CHECK_MAX_LEN) ? CHAR_TOKEN_CHECK_MAX_LEN : size;
    for (size_t i = 0; i < loopCount; i++) {
        MmsDecodeBuffer::CharIsToken(data[i]);
    }

    // Test specific boundary cases for CharIsToken
    MmsDecodeBuffer::CharIsToken(0x00);   // below minToken (33)
    MmsDecodeBuffer::CharIsToken(0x20);   // below minToken (33) - space
    MmsDecodeBuffer::CharIsToken(0x21);   // '!' - valid token
    MmsDecodeBuffer::CharIsToken(0x22);   // '"' - special, excluded
    MmsDecodeBuffer::CharIsToken(0x7E);   // '~' - valid token
    MmsDecodeBuffer::CharIsToken(0x7F);   // above maxToken (126) - DEL
}

void TestCharIsTokenBoundaryValues()
{
    // Test static method CharIsToken with all boundary values
    MmsDecodeBuffer::CharIsToken(0x00);
    MmsDecodeBuffer::CharIsToken(0x20);
    MmsDecodeBuffer::CharIsToken(0x21);
    MmsDecodeBuffer::CharIsToken(0x22);
    MmsDecodeBuffer::CharIsToken(0x7E);
    MmsDecodeBuffer::CharIsToken(0x7F);
}

void TestEmptyDecodeBufferMethods()
{
    // Test empty buffer - all decode methods should handle gracefully
    MmsDecodeBuffer emptyBuffer;
    uint8_t byteVal = 0;
    emptyBuffer.PeekOneByte(byteVal);
    emptyBuffer.GetOneByte(byteVal);

    uint32_t uintVar = 0;
    uint32_t count = 0;
    emptyBuffer.DecodeUintvar(uintVar, count);

    uint8_t shortLen = 0;
    emptyBuffer.DecodeShortLength(shortLen);

    uint32_t valueLength = 0;
    emptyBuffer.DecodeValueLength(valueLength);
    emptyBuffer.DecodeValueLengthReturnLen(valueLength, count);

    std::string str;
    uint32_t len = 0;
    emptyBuffer.DecodeText(str, len);
    emptyBuffer.DecodeTokenText(str, len);
    emptyBuffer.DecodeQuotedText(str, len);

    uint64_t longVal = 0;
    emptyBuffer.DecodeShortInteger(shortLen);
    emptyBuffer.DecodeLongInteger(longVal);
    emptyBuffer.DecodeInteger(longVal);

    emptyBuffer.DecodeIsString();
    emptyBuffer.DecodeIsShortInt();
    emptyBuffer.DecodeIsValueLength();

    emptyBuffer.IncreasePointer(POINTER_TEST_OFFSET);
    emptyBuffer.DecreasePointer(POINTER_MARK_POSITION);
    emptyBuffer.MarkPosition();
    emptyBuffer.UnMarkPosition();

    emptyBuffer.ReadDataBuffer(0);
    emptyBuffer.ReadDataBuffer(0, EMPTY_BUFFER_READ_LEN);
}

void DoSomethingInterestingWithMyAPI(const uint8_t *data, size_t size)
{
    // ===== Baseline tests: always run, even with empty data =====
    TestCharIsTokenBoundaryValues();
    TestEmptyDecodeBufferMethods();

    // ===== Fuzz-data-dependent tests: only if data is available =====
    if (data == nullptr || size == 0) {
        return;
    }

    // Setup: Write fuzz data into the decode buffer
    MmsDecodeBuffer decodeBuffer;
    std::unique_ptr<char[]> inputData = std::make_unique<char[]>(size);
    if (inputData == nullptr) {
        return;
    }
    if (memcpy_s(inputData.get(), size, reinterpret_cast<const char *>(data), size) != EOK) {
        return;
    }
    if (!decodeBuffer.WriteDataBuffer(std::move(inputData), static_cast<uint32_t>(size))) {
        return;
    }

    uint32_t dataSize = static_cast<uint32_t>(size);

    // 1. Base class methods
    TestReadDataBuffer(decodeBuffer, dataSize);

    // 2. Peek/Get byte operations
    decodeBuffer.curPosition_ = 0;
    TestPeekAndGetOneByte(decodeBuffer, dataSize);

    // 3. Pointer management
    TestPointerManagement(decodeBuffer, dataSize);

    // 4. DecodeUintvar
    decodeBuffer.curPosition_ = 0;
    TestDecodeUintvar(decodeBuffer, data, size);

    // 5. DecodeShortLength
    decodeBuffer.curPosition_ = 0;
    TestDecodeShortLength(decodeBuffer);

    // 6. DecodeValueLength / DecodeValueLengthReturnLen
    decodeBuffer.curPosition_ = 0;
    TestDecodeValueLength(decodeBuffer);

    // 7. Text decode methods
    decodeBuffer.curPosition_ = 0;
    TestDecodeText(decodeBuffer);

    // 8. Integer decode methods
    decodeBuffer.curPosition_ = 0;
    TestDecodeIntegers(decodeBuffer);

    // 9. Type detection methods
    decodeBuffer.curPosition_ = 0;
    TestTypeDetectMethods(decodeBuffer);

    // 10. CharIsToken with fuzz data
    TestCharIsTokenStatic(data, size);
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
