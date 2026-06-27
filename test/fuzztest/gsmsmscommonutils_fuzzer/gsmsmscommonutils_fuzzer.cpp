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

#define private public
#include "gsm_sms_common_utils.h"
#include "sms_pdu_buffer.h"
#include "securec.h"
#include "addsmstoken_fuzzer.h"

using namespace OHOS::Telephony;
namespace OHOS {

constexpr uint8_t MAX_GSM_7BIT_DATA_LEN_FUZZ = 160;
constexpr uint8_t MAX_BCD_LEN = 20;
constexpr uint8_t MAX_UNPACK_LEN = 200;

void TestPack7bitChar(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;

    // Case 1: Null userData -> returns false
    {
        SmsWriteBuffer buffer;
        utils.Pack7bitChar(buffer, nullptr, 5, 0);
    }

    // Case 2: dataLen > MAX_GSM_7BIT_DATA_LEN -> returns false
    {
        SmsWriteBuffer buffer;
        uint8_t testData[] = {0x41, 0x42, 0x43};
        utils.Pack7bitChar(buffer, testData, MAX_GSM_7BIT_DATA_LEN_FUZZ + 1, 0);
    }

    if (size == 0) {
        return;
    }

    // Case 3: fillBits = 0, dataLen > 0 (no fill, standard GSM 7-bit packing)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > 10) ? 10 : static_cast<uint8_t>(size);
        utils.Pack7bitChar(buffer, data, dataLen, 0);
    }

    // Case 4: fillBits > 0 (with fill bits)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > 8) ? 8 : static_cast<uint8_t>(size);
        uint8_t fillBits = (data[0] % 7) + 1; // fillBits: 1..7
        utils.Pack7bitChar(buffer, data, dataLen, fillBits);
    }

    // Case 5: fillBits = 7 (maximum fill)
    {
        SmsWriteBuffer buffer;
        uint8_t dataLen = (size > 5) ? 5 : static_cast<uint8_t>(size);
        utils.Pack7bitChar(buffer, data, dataLen, 7);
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
        utils.Pack7bitChar(buffer, twoData, 2, 0);
        // With fillBits=1, the second char triggers the shift==1 path
        utils.Pack7bitChar(buffer, twoData, 2, 1);
    }

    // Case 8: Max data length to exercise full loop
    {
        SmsWriteBuffer buffer;
        uint8_t maxData[MAX_GSM_7BIT_DATA_LEN_FUZZ] = {0};
        uint8_t copyLen = (size > MAX_GSM_7BIT_DATA_LEN_FUZZ) ?
            MAX_GSM_7BIT_DATA_LEN_FUZZ : static_cast<uint8_t>(size);
        if (copyLen > 0) {
            if (memcpy_s(maxData, sizeof(maxData), data, copyLen) == EOK) {
                utils.Pack7bitChar(buffer, maxData, copyLen, 0);
            }
        }
    }
}

void TestUnpack7bitChar(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;

    // Case 1: Null unpackData -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, 5, 0, nullptr, 10, dstIdx);
    }

    // Case 2: dataLen >= unpackDataLen -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t unpackBuf[10] = {0};
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, 10, 0, unpackBuf, 5, dstIdx);
    }

    // Case 3: fillBits > 7 -> returns false
    {
        SmsReadBuffer buffer("");
        uint8_t unpackBuf[10] = {0};
        uint8_t dstIdx = 0;
        utils.Unpack7bitChar(buffer, 5, 8, unpackBuf, 10, dstIdx);
    }

    if (size == 0) {
        return;
    }

    // Prepare packed data in SmsReadBuffer
    // For unpack to work, we need valid packed 7-bit data
    // First pack some data, then read it back
    {
        SmsWriteBuffer writeBuffer;
        uint8_t packLen = (size > 10) ? 10 : static_cast<uint8_t>(size);
        utils.Pack7bitChar(writeBuffer, data, packLen, 0);
        auto pduResult = writeBuffer.GetPduBuffer();
        if (pduResult != nullptr) {
            std::string packedStr(pduResult->begin(), pduResult->end());
            SmsReadBuffer readBuffer(packedStr);

            // Case 4: Normal unpack with fillBits = 0
            {
                uint8_t unpackBuf[MAX_UNPACK_LEN] = {0};
                uint8_t dstIdx = 0;
                utils.Unpack7bitChar(readBuffer, packLen, 0, unpackBuf, MAX_UNPACK_LEN, dstIdx);
            }
        }
    }

    // Case 5: Pack with fillBits, then unpack with same fillBits
    {
        SmsWriteBuffer writeBuffer;
        uint8_t fillBits = (data[0] % 6) + 1;
        uint8_t packLen = (size > 5) ? 5 : static_cast<uint8_t>(size);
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

void TestUnpack7bitCharForMiddlePart(const uint8_t *data, size_t size)
{
    // Case 1: Null buffer -> returns false
    {
        uint8_t unpackBuf[20] = {0};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(nullptr, 5, unpackBuf);
    }

    // Case 2: Null unpackData -> returns false
    {
        uint8_t buf[] = {0x41, 0x42};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(buf, 2, nullptr);
    }

    // Case 3: dataLen <= 0 -> returns false
    {
        uint8_t buf[] = {0x41};
        uint8_t unpackBuf[20] = {0};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(buf, 0, unpackBuf);
    }

    if (size == 0) {
        return;
    }

    // Case 4: Normal data, packed 7-bit for middle part (address format)
    {
        uint8_t unpackBuf[20] = {0};
        uint8_t dataLen = (size > 10) ? 10 : static_cast<uint8_t>(size);
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, dataLen, unpackBuf);
    }

    // Case 5: Data with enough length to trigger shift > 1 path
    {
        // Need at least 9 bytes for the shift > 1 path (i >= 9 triggers shiftNumber > 1)
        uint8_t unpackBuf[20] = {0};
        uint8_t dataLen = (size > 12) ? 12 : static_cast<uint8_t>(size);
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, dataLen, unpackBuf);
    }

    // Case 6: Data that contains 0x1B (escape char) to trigger flag path
    {
        // Test with 0x1B in data
        uint8_t unpackBuf[20] = {0};
        GsmSmsCommonUtils::Unpack7bitCharForMiddlePart(data, size > 15 ? 15 : static_cast<uint8_t>(size), unpackBuf);
    }
}

void TestDigitToBcd(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;

    // Case 1: Null digit -> returns false
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd(nullptr, 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 2: Null bcd -> returns false
    {
        uint8_t len = 0;
        utils.DigitToBcd("12345", 5, nullptr, MAX_BCD_LEN, len);
    }

    // Case 3: len >= bcdLen -> returns false (initial len too large)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = MAX_BCD_LEN;
        utils.DigitToBcd("12345", 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 4: Normal numeric digit string (even length)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("123456", 6, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 5: Normal numeric digit string (odd length, triggers fill F0)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12345", 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 6: With '#' character
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12#34", 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 7: With '*' character
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12*34", 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 8: With '+' character (should be skipped, returns false)
    {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        // '+' maps to HEX_VALUE_FE which is skipped, all chars skipped -> len stays 0
        // Then len + 1 >= bcdLen check -> will return false as expected
        utils.DigitToBcd("+1234", 5, bcdBuf, MAX_BCD_LEN, len);
    }

    // Case 9: Using fuzz data as digit string
    if (size > 0) {
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        char digitStr[MAX_BCD_LEN] = {0};
        uint8_t copyLen = (size > MAX_BCD_LEN - 1) ? (MAX_BCD_LEN - 1) : static_cast<uint8_t>(size);
        if (memcpy_s(digitStr, sizeof(digitStr), data, copyLen) == EOK) {
            digitStr[copyLen] = '\0';
            // Test with actual digit characters extracted from fuzz data
            char filteredDigits[MAX_BCD_LEN] = {0};
            uint8_t digitIdx = 0;
            for (uint8_t i = 0; i < copyLen && digitIdx < MAX_BCD_LEN - 1; i++) {
                if ((digitStr[i] >= '0' && digitStr[i] <= '9') ||
                    digitStr[i] == '*' || digitStr[i] == '#' || digitStr[i] == '+') {
                    filteredDigits[digitIdx++] = digitStr[i];
                }
            }
            filteredDigits[digitIdx] = '\0';
            if (digitIdx > 0) {
                utils.DigitToBcd(filteredDigits, digitIdx, bcdBuf, MAX_BCD_LEN, len);
            }
        }
    }

    // Case 10: Over-length edge case
    {
        uint8_t bcdBuf[2] = {0};
        uint8_t len = 0;
        utils.DigitToBcd("12345678901234567890", 20, bcdBuf, 2, len);
    }
}

void TestBcdToDigit(const uint8_t *data, size_t size)
{
    GsmSmsCommonUtils utils;

    // Case 1: Null bcd -> returns false
    {
        std::string digit;
        utils.BcdToDigit(nullptr, 5, digit, 20);
    }

    // Case 2: bcdLen = 0 -> returns false
    {
        uint8_t bcdBuf[] = {0x12, 0x34};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 0, digit, 20);
    }

    // Case 3: maxDigitLen = 0 -> returns false
    {
        uint8_t bcdBuf[] = {0x12, 0x34};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 2, digit, 0);
    }

    // Case 4: Normal BCD data (even pair)
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0x56};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 3, digit, 20);
    }

    // Case 5: BCD with F0 filler (odd number of digits)
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0xF5};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 3, digit, 20);
    }

    // Case 6: BCD with 0xF in lower nibble (odd digit end marker)
    {
        uint8_t bcdBuf[] = {0x12, 0x3F};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 2, digit, 20);
    }

    // Case 7: Using fuzz data as BCD
    if (size > 0) {
        uint8_t bcdLen = (size > 10) ? 10 : static_cast<uint8_t>(size);
        std::string digit;
        utils.BcdToDigit(data, bcdLen, digit, 30);
    }

    // Case 8: maxDigitLen too small
    {
        uint8_t bcdBuf[] = {0x12, 0x34, 0x56, 0x78};
        std::string digit;
        utils.BcdToDigit(bcdBuf, 4, digit, 3);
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
        if (utils.DigitToBcd("1234567890", 10, bcdBuf, MAX_BCD_LEN, len)) {
            std::string digit;
            utils.BcdToDigit(bcdBuf, len, digit, 20);
        }
    }

    // Round trip with odd digit count
    {
        GsmSmsCommonUtils utils;
        uint8_t bcdBuf[MAX_BCD_LEN] = {0};
        uint8_t len = 0;
        if (utils.DigitToBcd("12345", 5, bcdBuf, MAX_BCD_LEN, len)) {
            std::string digit;
            utils.BcdToDigit(bcdBuf, len, digit, 10);
        }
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
