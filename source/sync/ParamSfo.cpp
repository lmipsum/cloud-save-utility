// SPDX-License-Identifier: GPL-3.0-or-later
#include "sync/ParamSfo.h"

#include "binary/ByteOrder.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

// The PARAM.SFO layout, its value formats and the PARAMS owner fields follow
// https://www.psdevwiki.com/ps3/PARAM.SFO.
namespace
{
// The layout of a PARAM.SFO; every number in it is little-endian, whatever the console is.
const char kMagic[] = {'\0', 'P', 'S', 'F'};
const std::size_t kKeyTableOffset = 8;
const std::size_t kDataTableOffset = 12;
const std::size_t kEntryCountOffset = 16;
const std::size_t kHeaderSize = 20;
// Each entry of the index that follows the header.
const std::size_t kEntrySize = 16;
const std::size_t kEntryKeyOffset = 0;
const std::size_t kEntryFormat = 2;
const std::size_t kEntryLength = 4;
const std::size_t kEntryDataOffset = 12;
// A text value whose length counts the closing NUL, and one without a NUL.
const std::uint32_t kUtf8Format = 0x0204;
const std::uint32_t kRawUtf8Format = 0x0004;
const std::uint32_t kIntegerFormat = 0x0404;
const char kTitleKey[] = "TITLE";
const char kSubtitleKey[] = "SUB_TITLE";
const char kDetailKey[] = "DETAIL";
// The save's attributes; the game sets NODUPLICATE (CELL_SAVEDATA_ATTR_NODUPLICATE) on a save the
// system is not to copy.
const char kAttributeKey[] = "ATTRIBUTE";
const std::uint32_t kAttributeNoDuplicate = 1;
// The save's owner: in PARAMS, the user's number twice, the console's PSID and the PSN account
// id; the account id once more under ACCOUNT_ID.
const char kParamsKey[] = "PARAMS";
const char kAccountIdKey[] = "ACCOUNT_ID";
const std::size_t kParamsUserId = 0x18;
const std::size_t kParamsPsid = 0x1C;
const std::size_t kParamsUserIdAgain = 0x2C;
const std::size_t kParamsAccountId = 0x30;
const std::size_t kParamsOwnerEnd = kParamsAccountId + kAccountIdSize;

/** Where a value is in a PARAM.SFO. */
struct SfoValue
{
    std::size_t offset;
    std::size_t length;
    std::uint32_t format;
};

/**
 * Finds a key's value in a PARAM.SFO.
 * @param sfo the whole file
 * @param key the key
 * @param keySize the key's bytes with its closing NUL
 * @param value receives where its value is, which lies inside the file
 * @return false when the file is not a PARAM.SFO or has no such key
 */
bool FindValue(const std::string &sfo, const char *key, std::size_t keySize, SfoValue &value)
{
    if (sfo.size() < kHeaderSize || !sfo.starts_with(std::string_view(kMagic, sizeof kMagic)))
    {
        return false;
    }
    const std::size_t keyTable = ReadLittleEndian<std::uint32_t>(sfo, kKeyTableOffset);
    const std::size_t dataTable = ReadLittleEndian<std::uint32_t>(sfo, kDataTableOffset);
    const std::size_t entries = ReadLittleEndian<std::uint32_t>(sfo, kEntryCountOffset);
    if (entries > (sfo.size() - kHeaderSize) / kEntrySize || keyTable > sfo.size() ||
        dataTable > sfo.size())
    {
        return false;
    }
    for (std::size_t entry = 0; entry < entries; ++entry)
    {
        const std::size_t at = kHeaderSize + entry * kEntrySize;
        const std::size_t keyAt =
            keyTable + ReadLittleEndian<std::uint16_t>(sfo, at + kEntryKeyOffset);
        // The key's closing NUL is compared too, so a longer key does not match.
        if (keyAt >= sfo.size() || sfo.compare(keyAt, keySize, key, keySize) != 0)
        {
            continue;
        }
        const std::size_t length = ReadLittleEndian<std::uint32_t>(sfo, at + kEntryLength);
        const std::size_t offset = ReadLittleEndian<std::uint32_t>(sfo, at + kEntryDataOffset);
        // Compared by subtraction: on the console a sum of offsets could wrap around.
        if (offset > sfo.size() - dataTable || length > sfo.size() - dataTable - offset)
        {
            return false;
        }
        value = SfoValue{dataTable + offset, length,
                         ReadLittleEndian<std::uint16_t>(sfo, at + kEntryFormat)};
        return true;
    }
    return false;
}

/**
 * A text value of a PARAM.SFO.
 * @param sfo the whole file
 * @param key the key
 * @param keySize the key's bytes with its closing NUL
 * @return the text up to its first NUL; empty when the file has no such text
 */
std::string ReadText(const std::string &sfo, const char *key, std::size_t keySize)
{
    SfoValue text;
    if (!FindValue(sfo, key, keySize, text) || text.format != kUtf8Format)
    {
        return std::string();
    }
    const std::string value = sfo.substr(text.offset, text.length);
    return value.substr(0, value.find('\0'));
}

/** Finds PARAMS and ACCOUNT_ID, both long enough to hold the owner. */
bool FindOwner(const std::string &sfo, SfoValue &params, SfoValue &accountId)
{
    return FindValue(sfo, kParamsKey, sizeof kParamsKey, params) &&
           params.format == kRawUtf8Format && params.length >= kParamsOwnerEnd &&
           FindValue(sfo, kAccountIdKey, sizeof kAccountIdKey, accountId) &&
           accountId.format == kRawUtf8Format && accountId.length >= kAccountIdSize;
}
} // namespace

bool operator==(const SaveOwner &a, const SaveOwner &b)
{
    return a.userId == b.userId && a.psid == b.psid && a.accountId == b.accountId;
}

std::string ReadSfoTitle(const std::string &sfo)
{
    return ReadText(sfo, kTitleKey, sizeof kTitleKey);
}

SaveTexts ReadSfoTexts(const std::string &sfo)
{
    return SaveTexts{ReadSfoTitle(sfo), ReadText(sfo, kSubtitleKey, sizeof kSubtitleKey),
                     ReadText(sfo, kDetailKey, sizeof kDetailKey)};
}

bool ReadSfoOwner(const std::string &sfo, SaveOwner &owner)
{
    SfoValue params;
    SfoValue accountId;
    if (!FindOwner(sfo, params, accountId))
    {
        return false;
    }
    owner = SaveOwner{ReadLittleEndian<std::uint32_t>(sfo, params.offset + kParamsUserId),
                      sfo.substr(params.offset + kParamsPsid, kPsidSize),
                      sfo.substr(params.offset + kParamsAccountId, kAccountIdSize)};
    return true;
}

bool WriteSfoOwner(std::string &sfo, const SaveOwner &owner)
{
    SfoValue params;
    SfoValue accountId;
    if (owner.psid.size() != kPsidSize || owner.accountId.size() != kAccountIdSize ||
        !FindOwner(sfo, params, accountId))
    {
        return false;
    }
    WriteLittleEndian<std::uint32_t>(sfo, params.offset + kParamsUserId, owner.userId);
    sfo.replace(params.offset + kParamsPsid, kPsidSize, owner.psid);
    WriteLittleEndian<std::uint32_t>(sfo, params.offset + kParamsUserIdAgain, owner.userId);
    sfo.replace(params.offset + kParamsAccountId, kAccountIdSize, owner.accountId);
    sfo.replace(accountId.offset, kAccountIdSize, owner.accountId);
    return true;
}

bool ReadSfoCopyProtected(const std::string &sfo)
{
    SfoValue attribute;
    return FindValue(sfo, kAttributeKey, sizeof kAttributeKey, attribute) &&
           attribute.format == kIntegerFormat && attribute.length >= 4 &&
           (ReadLittleEndian<std::uint32_t>(sfo, attribute.offset) & kAttributeNoDuplicate) != 0;
}
