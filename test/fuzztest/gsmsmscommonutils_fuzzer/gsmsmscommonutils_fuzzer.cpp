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

#include "gsmsmscommonutils_fuzzer.h"

#include <cstdint>
#include <string>
#include <fuzzer/FuzzedDataProvider.h>

#include "gsm_sms_common_utils.h"
#include "sms_pdu_buffer.h"
#include "securec.h"

using namespace OHOS::Telephony;
namespace OHOS {
namespace {
// GSM 7-bit coding limits used by the fuzz driver
constexpr uint8_t MAX_GSM_7BIT_DATA_LEN_FUZZ = 160;
constexpr uint8_t MAX_BCD_LEN = 20;
constexpr uint8_t MAX_UNPACK_LEN = 200;

// Common test input/output lengths
constexpr uint8_t TEST_LEN_TWO = 2;
constexpr uint8_t TEST_LEN_THREE = 3;
constexpr uint8_t TEST_LEN_FOUR = 4;
constexpr uint8_t TEST_LEN_FIVE = 5;
constexpr uint8_t TEST_LEN_SIX = 6;
constexpr uint8_t TEST_LEN_TEN = 10;
constexpr uint8_t TEST_LEN_TWELVE = 12;
constexpr uint8_t TEST_LEN_FIFTEEN = 15;
constexpr uint8_t TEST_LEN_THIRTY = 30;

// GSM 7-bit fill-bit related values
constexpr uint8_t MAX_FILL_BITS = 7;
constexpr uint8_t INVALID_FILL_BITS = 8;
constexpr uint8_t FILL_CASE_DATA_LEN = 8;
constexpr uint8_t ROUNDTRIP_FILL_BITS_RANGE = 6;

// Buffers and capacities used by the unpack test cases
constexpr uint8_t UNPACK_BUF_CAPACITY = 10;
constexpr uint8_t MIDDLE_PART_BUF_CAPACITY = 20;

void TestPack7bitCharBaseline(GsmSmsCommonUtils &utils)
{
    // Case 1: Null userData -> returns false
    {
        SmsWriteBuffer buffer;
        utils.Pack7bitChar(buffer, nullptr, TEST_LEN_FIVE, 0);
    }

    // Case 2: dataLen > MAX_GSM_7BIT_DATA_LEN -> returns false
    {
        SmsWriteBuffer buffer;
        uint8_t testData[] = {0x41, 0x42, 0x43};
        utils.Pack7bitChar(buffer, testData, MAX_GSM_7BIT_DATA_LEN_FUZZ + 1, 0);
    }
}

void TestPack7bitCharWithData(GsmSmsCommonUtils &utils, const uint8_t *data, size_t size)
{
    // Case 3: fillBits = 0, dataLen > 0 (no fill, standard GSM 7-bit packing)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > TEST_LEN_TEN) ? TEST_LEN_TEN : static_cast<uint8_t>(size);
        utils.Pack7bitChar(buffer, data, dataLen, 0);
    }

    // Case 4: fillBits > 0 (with fill bits)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > FILL_CASE_DATA_LEN) ? FILL_CASE_DATA_LEN : static_cast<uint8_t>(size);
        uint8_t fillBits = (data[0] % MAX_FILL_BITS) + 1; // fillBits: 1..7
        utils.Pack7bitChar(buffer, data, dataLen, fillBits);
    }

    // Case 5: fillBits = 7 (maximum fill)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > TEST_LEN_FIVE) ? TEST_LEN_FIVE : static_cast<uint8_t>(size);
        utils.Pack7bitChar(buffer, data, dataLen, MAX_FILL_BITS);
    }

    // Case 6: Exact single char at various positions
    {
        SmsWriteBuffer buffer;
        uint8_t singleData[] = {0x41};
        utils.Pack7bitChar(buffer, singleData, 1, 0);
    }

    // Case 7: Two chars, fillBits = 1 to trigger shift=1 path
    {
        SmsWriteBuffer buffer;
        uint8_t twoData[] = {0x41, 0x42};
        utils.Pack7bitChar(buffer, twoData, TEST_LEN_TWO, 0);
        // With fillBits=1, the second char triggers the shift==1 path
        utils.Pack7bitChar(buffer, twoData, TEST_LEN_TWO, 1);
    }

    // Case 8: Max data length to exercise full loop
    SmsWriteBuffer maxBuffer;
    uint8_t maxData[MAX_GSM_7BIT_DATA_LEN_FUZZ] = {0};
    uint8_t copyLen = (size > MAX_GSM_7BIT_DATA_LEN_FUZZ) ?
        MAX_GSM_7BIT_DATA_LEN_FUZZ : static_cast<uint8_t>(size);
    if (copyLen == 0) {
        return;
    }
    if (memcpy_s(maxData, sizeof(maxData), data, copyLen) != EOK) {
        return;
    }
    utils.Pack7bitChar(maxBuffer, maxData, copyLen, 0);
}

void TestPack7bitChar(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;
    TestPack7bitCharBaseline(utils);
    if (size == 0) {
        return;
    }
    TestPack7bitCharWithData(utils, data, size);
}

void TestUnpack7bitCharBaseline(GsmSmsCommonUtils &utils)
{
    // Case 1: Null unpackData -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, TEST_LEN_FIVE, 0, nullptr, UNPACK_BUF_CAPACITY, dstIdx);
    }

    // Case 2: dataLen >= unpackDataLen -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t unpackBuf[UNPACK_BUF_CAPACITY] = {0};
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, TEST_LEN_TEN, 0, unpackBuf, TEST_LEN_FIVE, dstIdx);
    }

    // Case 3: fillBits > 7 -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t unpackBuf[UNPACK_BUF_CAPACITY] = {0};
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, TEST_LEN_FIVE, INVALID_FILL_BITS, unpackBuf,
            UNPACK_BUF_CAPACITY, dstIdx);
    }
}

void TestUnpack7bitCharWithData(GsmSmsCommonUtils &utils, const uint8_t *data, size_t size)
{
    // Prepare packed data in SmsReadBuffer
    // For unpack to work, we need valid packed 7-bit data
    // First pack some data, then read it back

    // Case 4: Normal unpack with fillBits = 0
    {
        SmsWriteBuffer writeBuffer;
        uint8_t packLen = (size > TEST_LEN_TEN) ? TEST_LEN_TEN : static_cast<uint8_t>(size);
        utils.Pack7bitChar(writeBuffer, data, packLen, 0);
        auto pduResult = writeBuffer.GetPduBuffer();
        if (pduResult != nullptr) {
            std::string packedStr(pduResult->begin(), pduResult->end());
            SmsReadBuffer readBuffer(packedStr);
            uint8_t unpackBuf[MAX_UNPACK_LEN] = {0};
            uint8_t dstIdx = 0;
            utils.Unpack7bitChar(readBuffer, packLen, 0, unpackBuf, MAX_UNPACK_LEN, dstIdx);
        }
    }

    // Case 5: Pack with fillBits, then unpack with same fillBits
    {
        SmsWriteBuffer writeBuffer;
        uint8_t fillBits = (data[0] % ROUNDTRIP_FILL_BITS_RANGE) + 1;
        uint8_t packLen = (size > TEST_LEN_FIVE) ? TEST_LEN_FIVE : static_cast<uint8_t>(size);
        utils.Pack7bitChar(writeBuffer, data, packLen, fillBits);
        auto pduResult = writeBuffer.GetPduBuffer();
        if (pduResult != nullptr) {
            std::string packedStr(pduResult->begin(), pduResult->end());
            SmsReadBuffer readBuffer(packedStr);
            uint8_t unpackBuf[MAX_UNPACK_LEN] = {0};
            uint8_t dstIdx = 0;
            utils.Unpack7bitChar(readBuffer, packLen, fillBits, unpackBuf, MAX_UNPACK_LEN, dstIdx);
        }
    }
}

void TestUnpack7bitChar(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;
    TestUnpack7bitCharBaseline(utils);
    if (size == 0) {
        return;
    }
    TestUnpack7bitCharWithData(utils, data, size);
}

// Decode-only branch: feed raw, possibly malformed packed bytes straight into the
// decoder instead of reusing Pack7bitChar output. Decode input, declared data length
// and fill bits are consumed independently from the fuzz data.
void TestUnpack7bitCharIndependent(const uint8_t *data, size_t size)
{
    FuzzedDataProvider fdp(data, size);
    uint8_t fillBits = fdp.ConsumeIntegralInRange<uint8_t>(0, MAX_FILL_BITS);
    uint8_t dataLen = fdp.ConsumeIntegralInRange<uint8_t>(1, MAX_UNPACK_LEN - 1);
    std::string packed = fdp.ConsumeRandomLengthString(size);

    GsmSmsCommonUtils utils;
    SmsReadBuffer readBuffer(packed);
    uint8_t unpackBuf[MAX_UNPACK_LEN] = {0};
    uint8_t dstIdx = 0;
    bool ret = utils.Unpack7bitChar(readBuffer, dataLen, fillBits, unpackBuf, MAX_UNPACK_LEN, dstIdx);
    (void)ret;
}

void TestUnpack7bitCharForMiddlePart(const uint8_t *data, size_t size)
{
    // Case 1: Null buffer -> returns false
    {
        uint8_t unpackBuf[MIDDLE_PART_BUF_CAPACITY] = {0};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(nullptr, TEST_LEN_FIVE, unpackBuf);
    }

    // Case 2: Null unpackData -> returns false
    {
        uint8_t buf[] = {0x41, 0x42};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(buf, TEST_LEN_TWO, nullptr);
    }

    // Case 3: dataLen <= 0 -> returns false
    {
        uint8_t buf[] = {0x41};
        uint8_t unpackBuf[MIDDLE_PART_BUF_CAPACITY] = {0};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(buf, 0, unpackBuf);
    }

    if (size == 0) {
        return;
    }

    // Case 4: Normal data, packed 7-bit for middle part (address format)
    {
        uint8_t unpackBuf[MIDDLE_PART_BUF_CAPACITY] = {0};
        uint8_t dataLen = (size > TEST_LEN_TEN) ? TEST_LEN_TEN : static_cast<uint8_t>(size);
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, dataLen, unpackBuf);
    }

    // Case 5: Data with enough length to trigger shift > 1 path
    {
        // Need at least 9 bytes for the shift > 1 path (i >= 9 triggers shiftNumber > 1)
        uint8_t unpackBuf[MIDDLE_PART_BUF_CAPACITY] = {0};
        uint8_t dataLen = (size > TEST_LEN_TWELVE) ? TEST_LEN_TWELVE : static_cast<uint8_t>(size);
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, dataLen, unpackBuf);
    }

    // Case 6: Data that contains 0x1B (escape char) to trigger flag path
    {
        // Test with 0x1B in data
        uint8_t unpackBuf[MIDDLE_PART_BUF_CAPACITY] = {0};
        uint8_t dataLen = (size > TEST_LEN_FIFTEEN) ? TEST_LEN_FIFTEEN : static_cast<uint8_t>(size);
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, dataLen, unpackBuf);
    }
}

void TestDigitToBcdFixedInputs(GsmSmsCommonUtils &utils)
{
    // Case 1: Null digit -> returns false
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd(nullptr, TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 2: Null bcd -> returns false
    {
        uint8_t len = 0;
        utils.DigitToBcd("12345", TEST_LEN_FIVE, nullptr, MAX_BCD_LEN, len);
    }

    // Case 3: len >= bcdLen -> returns false (initial len too large)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = MAX_BCD_LEN;
        utils.DigitToBcd("12345", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 4: Normal numeric digit string (even length)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("123456", TEST_LEN_SIX, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 5: Normal numeric digit string (odd length, triggers fill F0)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12345", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 6: With '#' character
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12#34", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 7: With '*' character
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12*34", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 8: With '+' character (should be skipped, returns false)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        // '+' maps to HEX_VALUE_FE which is skipped, all chars skipped -> len stays 0
        // Then len + 1 >= bcdLen check -> will return false as expected
        utils.DigitToBcd("+1234", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len);
    }
}

uint8_t FilterDigitCharacters(const char *digitStr, uint8_t copyLen, char *filteredDigits)
{
    uint8_t digitIdx = 0;
    for (uint8_t i = 0; i < copyLen && digitIdx < MAX_BCD_LEN - 1; i++) {
        if ((digitStr[i] >= '0' && digitStr[i] <= '9') ||
            digitStr[i] == '*' || digitStr[i] == '#' || digitStr[i] == '+') {
            filteredDigits[digitIdx++] = digitStr[i];
        }
    }
    filteredDigits[digitIdx] = '\0';
    return digitIdx;
}

// Case 9: Using fuzz data as digit string
void TestDigitToBcdWithFuzzData(GsmSmsCommonUtils &utils, const uint8_t *data, size_t size)
{
    if (size == 0) {
        return;
    }
    char digitStr[MAX_BCD_LEN] = {0};
    uint8_t copyLen = (size > MAX_BCD_LEN - 1) ? (MAX_BCD_LEN - 1) : static_cast<uint8_t>(size);
    if (memcpy_s(digitStr, sizeof(digitStr), data, copyLen) != EOK) {
        return;
    }
    digitStr[copyLen] = '\0';
    // Test with actual digit characters extracted from fuzz data
    char filteredDigits[MAX_BCD_LEN] = {0};
    uint8_t digitIdx = FilterDigitCharacters(digitStr, copyLen, filteredDigits);
    if (digitIdx == 0) {
        return;
    }
    uint8_t bcdBuf[MAX_BCD_LEN] = {0};
    uint8_t len = 0;
    utils.DigitToBcd(filteredDigits, digitIdx, bcdBuf, MAX_BCD_LEN, len);
}

void TestDigitToBcd(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;
    TestDigitToBcdFixedInputs(utils);

    // Case 10: Over-length edge case
    {
        uint8_t bcdBuf[TEST_LEN_TWO] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12345678901234567890", MAX_BCD_LEN, bcdBuf, TEST_LEN_TWO, len);
    }

    TestDigitToBcdWithFuzzData(utils, data, size);
}

void TestBcdToDigit(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;

    // Case 1: Null bcd -> returns false
    {
        std::string digit;
        utils.BcdToDigit(nullptr, TEST_LEN_FIVE, digit, MAX_BCD_LEN);
    }

    // Case 2: bcdLen = 0 -> returns false
    {
        uint8_t bcdBuf[] = {0x12, 0x34};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 0, digit, MAX_BCD_LEN);
    }

    // Case 3: maxDigitLen = 0 -> returns false
    {
        uint8_t bcdBuf[] = {0x12, 0x34};
        std::string digit;
        utils.BcdToDigit(bcdBuf, TEST_LEN_TWO, digit, 0);
    }

    // Case 4: Normal BCD data (even pair)
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0x56};
        std::string digit;
        utils.BcdToDigit(bcdBuf, TEST_LEN_THREE, digit, MAX_BCD_LEN);
    }

    // Case 5: BCD with F0 filler (odd number of digits)
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0xF5};
        std::string digit;
        utils.BcdToDigit(bcdBuf, TEST_LEN_THREE, digit, MAX_BCD_LEN);
    }

    // Case 6: BCD with 0xF in lower nibble (odd digit end marker)
    {
        uint8_t bcdBuf[] = {0x12, 0x3F};
        std::string digit;
        utils.BcdToDigit(bcdBuf, TEST_LEN_TWO, digit, MAX_BCD_LEN);
    }

    // Case 7: Using fuzz data as BCD
    if (size > 0) {
        uint8_t bcdLen = (size > TEST_LEN_TEN) ? TEST_LEN_TEN : static_cast<uint8_t>(size);
        std::string digit;
        utils.BcdToDigit(data, bcdLen, digit, TEST_LEN_THIRTY);
    }

    // Case 8: maxDigitLen too small
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0x56, 0x78};
        std::string digit;
        utils.BcdToDigit(bcdBuf, TEST_LEN_FOUR, digit, TEST_LEN_THREE);
    }
}

void DoSomethingInterestingWithMyAPI(const uint8_t *data, size_t size)
{
    if (data == nullptr || size == 0) {
        return;
    }

    // Test Pack7bitChar - GSM 7-bit encoding with various fill bits patterns
    TestPack7bitChar(data, size);

    // Test Unpack7bitChar - GSM 7-bit decoding
    TestUnpack7bitChar(data, size);

    // Test Unpack7bitChar with independently mutated decode input/length/fill bits
    TestUnpack7bitCharIndependent(data, size);

    // Test Unpack7bitCharForMiddlePart - static method for address unpacking
    TestUnpack7bitCharForMiddlePart(data, size);

    // Test DigitToBcd - convert digit string to BCD format
    TestDigitToBcd(data, size);

    // Test BcdToDigit - convert BCD format to digit string
    TestBcdToDigit(data, size);

    // Also test the reverse round-trip: DigitToBcd -> BcdToDigit
    {
        GsmSmsCommonUtils utils;
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        if (utils.DigitToBcd("1234567890", TEST_LEN_TEN, bcdBuf, MAX_BCD_LEN, len)) {
            std::string digit;
            utils.BcdToDigit(bcdBuf, len, digit, MAX_BCD_LEN);
        }
    }

    // Round trip with odd digit count
    {
        GsmSmsCommonUtils utils;
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        if (utils.DigitToBcd("12345", TEST_LEN_FIVE, bcdBuf, MAX_BCD_LEN, len)) {
            std::string digit;
            utils.BcdToDigit(bcdBuf, len, digit, TEST_LEN_TEN);
        }
    }
}
} // namespace
} // namespace OHOS

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* Run your code on data */
    OHOS::DoSomethingInterestingWithMyAPI(data, size);
    return 0;
}
