/*
 * Copyright (C) 2021 Huawei Device Co., Ltd.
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

#ifndef NAPI_SMS_H
#define NAPI_SMS_H

#include <codecvt>
#include <cstring>
#include <locale>
#include <memory>
#include <string>
#include <vector>

#include "napi_sms_util.h"
#include "sms_service_manager_client.h"
#include "telephony_log_wrapper.h"
#include "telephony_types.h"

namespace OHOS {
namespace Telephony {
const int32_t DEFAULT_ERROR = -1;
const int32_t MESSAGE_UNKNOWN_STATUS = -1;
const int32_t MESSAGE_PARAMETER_NOT_MATCH = 0;
const int32_t TEXT_MESSAGE_PARAMETER_MATCH = 1;
const int32_t RAW_DATA_MESSAGE_PARAMETER_MATCH = 2;
constexpr int32_t MAX_TEXT_SHORT_MESSAGE_LENGTH = 4096;
constexpr size_t BUFF_LENGTH = 1001;
constexpr int32_t PROPERTY_NAME_SIZE = 1001;
constexpr int32_t NORMAL_STRING_SIZE = 1001;
constexpr int32_t NONE_PARAMETER = 0;
constexpr int32_t ONE_PARAMETER = 1;
constexpr int32_t TWO_PARAMETERS = 2;
constexpr int32_t THREE_PARAMETERS = 3;
constexpr int32_t FOUR_PARAMETERS = 4;
constexpr int32_t PARAMETERS_INDEX_TWO = 2;
constexpr int32_t INVALID_PORT = -1;
constexpr int32_t MIN_PORT = 0;
constexpr int32_t MAX_PORT = 0xffff;
constexpr int32_t CB_RANGE_LIST_MAX_SIZE = 256;
constexpr int16_t ARRAY_INDEX_FIRST = 0;
constexpr int16_t ARRAY_INDEX_SECOND = 1;
constexpr int16_t ARRAY_INDEX_THIRD = 2;
constexpr int16_t DATA_LENGTH_ONE = 1;
constexpr int16_t EMERGENCY_RESCUE_MSG_MAX_LEN = 280;

enum class ShortMessageClass {
    /** Indicates an unknown type. */
    UNKNOWN,
    /** Indicates an instant message, which is displayed immediately after being received. */
    INSTANT_MESSAGE,
    /** Indicates an SMS message that can be stored on the device or SIM card based on the storage status. */
    OPTIONAL_MESSAGE,
    /** Indicates an SMS message containing SIM card information, which is to be stored in a SIM card. */
    SIM_MESSAGE,
    /** Indicates an SMS message to be forwarded to another device. */
    FORWARD_MESSAGE
};

enum SendSmsResult {
    /**
     * Indicates that the SMS message is successfully sent.
     */
    SEND_SMS_SUCCESS = 0,

    /**
     * Indicates that sending the SMS message fails due to an unknown reason.
     */
    SEND_SMS_FAILURE_UNKNOWN = 1,

    /**
     * Indicates that sending the SMS fails because the modem is powered off.
     */
    SEND_SMS_FAILURE_RADIO_OFF = 2,

    /**
     * Indicates that sending the SMS message fails because the network is unavailable
     * or does not support sending or reception of SMS messages.
     */
    SEND_SMS_FAILURE_SERVICE_UNAVAILABLE = 3
};

enum RanType {
    TYPE_GSM = 1,
    TYPE_CDMA = 2,
};

enum SmsShortCodeType {
    /**
     * Indicates the SMS destination address is an unknown short code type.
     */
    SMS_SHORT_CODE_TYPE_UNKNOWN = -1,

    /**
     * Indicates the SMS destination address is a not premium short code type.
     */
    SMS_SHORT_CODE_TYPE_NOT_PREMIUM = 0,

    /**
     * Indicates the SMS destination address is a possible premium short code type.
     */
    SMS_SHORT_CODE_TYPE_POSSIBLE_PREMIUM = 1,
};

struct SendMessageContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::u16string destinationHost = u"";
    std::u16string serviceCenter = u"";
    std::u16string textContent = u"";
    std::vector<uint8_t> rawDataContent;
    napi_ref thisVarRef = nullptr;
    napi_async_work work = nullptr;
    napi_ref sendCallbackRef = nullptr;
    napi_ref deliveryCallbackRef = nullptr;
    int32_t messageType = MESSAGE_PARAMETER_NOT_MATCH;
    uint16_t destinationPort = 0;
    bool isPersist = true;
};

struct CreateMessageContext : BaseContext {
    std::vector<unsigned char> pdu {};
    std::string specification = "";
    ShortMessage *shortMessage = nullptr;
};

struct SetDefaultSmsSlotIdContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    bool setResult = false;
};

struct IsImsSmsSupportedContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    bool setResult = false;
};

struct GetDefaultSmsSlotIdContext : BaseContext {
    int32_t defaultSmsSlotId = DEFAULT_SIM_SLOT_ID;
};

struct GetDefaultSmsSimIdContext : BaseContext {
    int32_t defaultSmsSimId = DEFAULT_SIM_SLOT_ID;
};

struct SetSmscAddrContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string smscAddr = "";
    bool setResult = false;
};

struct GetSmscAddrContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string smscAddr = "";
};

struct AddSimMessageContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string smsc = "";
    std::string pdu = "";
    int32_t status = MESSAGE_UNKNOWN_STATUS;
    bool addResult = false;
};

struct DelSimMessageContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    int32_t msgIndex = DEFAULT_ERROR;
    bool deleteResult = false;
};

struct UpdateSimMessageContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    int32_t msgIndex = DEFAULT_ERROR;
    bool updateResult = false;
    int32_t newStatus = MESSAGE_UNKNOWN_STATUS;
    std::string pdu = "";
    std::string smsc = "";
};

struct GetAllSimMessagesContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::vector<ShortMessage> messageArray;
};

struct CBConfigContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    bool enable = false;
    int32_t startMessageId = DEFAULT_ERROR;
    int32_t endMessageId = DEFAULT_ERROR;
    int32_t ranType = DEFAULT_ERROR;
    bool setResult = false;
};

struct CBConfigListContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::vector<int32_t> messageIds;
    int32_t ranType = DEFAULT_ERROR;
    bool setResult = false;
};

struct SplitMessageContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string content = "";
    std::vector<std::u16string> messageArray;
};

struct EmergRescueMsgAsyncContext : BaseContext {
    int32_t remoteId = 0;
    std::string message = "";
    int32_t result = -1;
};

struct GetSmsSegmentsInfoContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string content = "";
    bool force7BitCode = false;
    int32_t splitCount = 0;
    int32_t encodeCount = 0;
    int32_t encodeCountRemaining = 0;
    ISmsServiceInterface::SmsSegmentsInfo::SmsSegmentCodeScheme scheme;
};

struct GetSmsShortCodeTypeContext : BaseContext {
    int32_t slotId = DEFAULT_SIM_SLOT_ID;
    std::string destAddr = "";
    SmsShortCodeType smsShortCodeType = SmsShortCodeType::SMS_SHORT_CODE_TYPE_UNKNOWN;
};

template<typename T>
struct SingleValueContext : BaseContext {
    T value;
};
} // namespace Telephony
} // namespace OHOS
#endif // NAPI_SMS_H