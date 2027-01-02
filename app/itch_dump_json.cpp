// this file helps to Check "if our Itch Message Decoder decodes the itch messages rightfully" and we can do that by inspecting the json file created by running this file

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include "market_data/itch/ItchDispatcher.h"

namespace
{

    // ============================================================
    // JSON helpers (no external dependencies)
    // ============================================================

    std::string escapeJson(std::string_view input)
    {
        std::string out;
        out.reserve(input.size() + 4);

        for (unsigned char c : input)
        {
            switch (c)
            {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20 || c > 0x7E)
                {
                    constexpr char hex[] = "0123456789ABCDEF";
                    out += "\\u00";
                    out.push_back(hex[(c >> 4) & 0x0F]);
                    out.push_back(hex[c & 0x0F]);
                }
                else
                {
                    out.push_back(static_cast<char>(c));
                }
                break;
            }
        }

        return out;
    }

    std::string charToJson(char c)
    {
        return "\"" + escapeJson(std::string_view(&c, 1)) + "\"";
    }

    std::string stringToJson(std::string_view s)
    {
        return "\"" + escapeJson(s) + "\"";
    }

    // ============================================================
    // BinaryFILE record reader (2-byte big-endian length prefix)
    // ============================================================

    bool readNextBinaryFileRecord(
        std::istream &stream,
        std::vector<std::uint8_t> &buffer)
    {
        std::uint8_t lenBytes[2]{};
        if (!stream.read(reinterpret_cast<char *>(lenBytes), 2))
        {
            return false; // EOF
        }

        const std::uint16_t length =
            static_cast<std::uint16_t>(
                (static_cast<std::uint16_t>(lenBytes[0]) << 8) |
                static_cast<std::uint16_t>(lenBytes[1]));

        if (length == 0)
        {
            return false; // End-of-session marker
        }

        buffer.resize(length);
        if (!stream.read(reinterpret_cast<char *>(buffer.data()), length))
        {
            return false; // Truncated record
        }

        return true;
    }

    // ============================================================
    // Variant -> JSON serializer for all 19 ITCH 5.0 message types
    // ============================================================

    template <typename T>
    std::string messageToJson(
        std::uint64_t recordIndex,
        char rawType,
        std::size_t rawLength,
        const T &msg)
    {
        std::ostringstream oss;
        oss << "  {\n"
            << "    \"index\": " << recordIndex << ",\n"
            << "    \"raw_type\": " << charToJson(rawType) << ",\n"
            << "    \"raw_length\": " << rawLength << ",\n"
            << "    \"stock_locate\": " << msg.stockLocate << ",\n"
            << "    \"tracking_number\": " << msg.trackingNumber << ",\n"
            << "    \"timestamp\": " << msg.timestamp;

        using M = std::decay_t<T>;

        if constexpr (std::is_same_v<M, llt::itch::SystemEventMessage>)
        {
            oss << ",\n    \"message_name\": \"SystemEvent\""
                << ",\n    \"event_code\": " << charToJson(msg.eventCode);
        }
        else if constexpr (std::is_same_v<M, llt::itch::StockDirectoryMessage>)
        {
            oss << ",\n    \"message_name\": \"StockDirectory\""
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"market_category\": " << charToJson(msg.marketCategory)
                << ",\n    \"financial_status_indicator\": " << charToJson(msg.financialStatusIndicator)
                << ",\n    \"round_lot_size\": " << msg.roundLotSize
                << ",\n    \"round_lots_only\": " << charToJson(msg.roundLotsOnly)
                << ",\n    \"issue_classification\": " << charToJson(msg.issueClassification)
                << ",\n    \"issue_sub_type\": " << stringToJson(std::string_view(msg.issueSubType.data(), msg.issueSubType.size()))
                << ",\n    \"authenticity\": " << charToJson(msg.authenticity)
                << ",\n    \"short_sale_threshold_indicator\": " << charToJson(msg.shortSaleThresholdIndicator)
                << ",\n    \"ipo_flag\": " << charToJson(msg.ipoFlag)
                << ",\n    \"luld_reference_price_tier\": " << charToJson(msg.luldReferencePriceTier)
                << ",\n    \"etp_flag\": " << charToJson(msg.etpFlag)
                << ",\n    \"etp_leverage_factor\": " << msg.etpLeverageFactor
                << ",\n    \"inverse_indicator\": " << charToJson(msg.inverseIndicator);
        }
        else if constexpr (std::is_same_v<M, llt::itch::StockTradingActionMessage>)
        {
            oss << ",\n    \"message_name\": \"StockTradingAction\""
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"trading_state\": " << charToJson(msg.tradingState)
                << ",\n    \"reserved\": " << charToJson(msg.reserved)
                << ",\n    \"reason\": " << stringToJson(msg.reasonView());
        }
        else if constexpr (std::is_same_v<M, llt::itch::RegShoRestrictionMessage>)
        {
            oss << ",\n    \"message_name\": \"RegShoRestriction\""
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"reg_sho_action\": " << charToJson(msg.regShoAction);
        }
        else if constexpr (std::is_same_v<M, llt::itch::MarketParticipantPositionMessage>)
        {
            oss << ",\n    \"message_name\": \"MarketParticipantPosition\""
                << ",\n    \"mpid\": " << stringToJson(msg.mpidView())
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"primary_market_maker\": " << charToJson(msg.primaryMarketMaker)
                << ",\n    \"market_maker_mode\": " << charToJson(msg.marketMakerMode)
                << ",\n    \"market_participant_state\": " << charToJson(msg.marketParticipantState);
        }
        else if constexpr (std::is_same_v<M, llt::itch::MwcbDeclineLevelMessage>)
        {
            oss << ",\n    \"message_name\": \"MwcbDeclineLevel\""
                << ",\n    \"level1\": " << msg.level1
                << ",\n    \"level2\": " << msg.level2
                << ",\n    \"level3\": " << msg.level3;
        }
        else if constexpr (std::is_same_v<M, llt::itch::MwcbStatusMessage>)
        {
            oss << ",\n    \"message_name\": \"MwcbStatus\""
                << ",\n    \"breached_level\": " << charToJson(msg.breachedLevel);
        }
        else if constexpr (std::is_same_v<M, llt::itch::LuldAuctionCollarMessage>)
        {
            oss << ",\n    \"message_name\": \"LuldAuctionCollar\""
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"auction_collar_reference_price\": " << msg.auctionCollarReferencePrice
                << ",\n    \"upper_auction_collar_price\": " << msg.upperAuctionCollarPrice
                << ",\n    \"lower_auction_collar_price\": " << msg.lowerAuctionCollarPrice
                << ",\n    \"auction_collar_extension\": " << msg.auctionCollarExtension;
        }
        else if constexpr (std::is_same_v<M, llt::itch::AddOrderMessage>)
        {
            oss << ",\n    \"message_name\": \"AddOrder\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"buy_sell_indicator\": " << charToJson(msg.buySellIndicator)
                << ",\n    \"shares\": " << msg.shares
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"price\": " << msg.price;
        }
        else if constexpr (std::is_same_v<M, llt::itch::AddOrderWithMpidMessage>)
        {
            oss << ",\n    \"message_name\": \"AddOrderWithMpid\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"buy_sell_indicator\": " << charToJson(msg.buySellIndicator)
                << ",\n    \"shares\": " << msg.shares
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"price\": " << msg.price
                << ",\n    \"attribution\": " << stringToJson(msg.attributionView());
        }
        else if constexpr (std::is_same_v<M, llt::itch::OrderExecutedMessage>)
        {
            oss << ",\n    \"message_name\": \"OrderExecuted\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"executed_shares\": " << msg.executedShares
                << ",\n    \"match_number\": " << msg.matchNumber;
        }
        else if constexpr (std::is_same_v<M, llt::itch::OrderExecutedWithPriceMessage>)
        {
            oss << ",\n    \"message_name\": \"OrderExecutedWithPrice\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"executed_shares\": " << msg.executedShares
                << ",\n    \"match_number\": " << msg.matchNumber
                << ",\n    \"printable\": " << charToJson(msg.printable)
                << ",\n    \"execution_price\": " << msg.executionPrice;
        }
        else if constexpr (std::is_same_v<M, llt::itch::OrderCancelMessage>)
        {
            oss << ",\n    \"message_name\": \"OrderCancel\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"cancelled_shares\": " << msg.cancelledShares;
        }
        else if constexpr (std::is_same_v<M, llt::itch::OrderDeleteMessage>)
        {
            oss << ",\n    \"message_name\": \"OrderDelete\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber;
        }
        else if constexpr (std::is_same_v<M, llt::itch::OrderReplaceMessage>)
        {
            oss << ",\n    \"message_name\": \"OrderReplace\""
                << ",\n    \"original_order_reference_number\": " << msg.originalOrderReferenceNumber
                << ",\n    \"new_order_reference_number\": " << msg.newOrderReferenceNumber
                << ",\n    \"shares\": " << msg.shares
                << ",\n    \"price\": " << msg.price;
        }
        else if constexpr (std::is_same_v<M, llt::itch::TradeMessage>)
        {
            oss << ",\n    \"message_name\": \"Trade\""
                << ",\n    \"order_reference_number\": " << msg.orderReferenceNumber
                << ",\n    \"buy_sell_indicator\": " << charToJson(msg.buySellIndicator)
                << ",\n    \"shares\": " << msg.shares
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"price\": " << msg.price
                << ",\n    \"match_number\": " << msg.matchNumber;
        }
        else if constexpr (std::is_same_v<M, llt::itch::CrossTradeMessage>)
        {
            oss << ",\n    \"message_name\": \"CrossTrade\""
                << ",\n    \"shares\": " << msg.shares
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"cross_price\": " << msg.crossPrice
                << ",\n    \"match_number\": " << msg.matchNumber
                << ",\n    \"cross_type\": " << charToJson(msg.crossType);
        }
        else if constexpr (std::is_same_v<M, llt::itch::BrokenTradeMessage>)
        {
            oss << ",\n    \"message_name\": \"BrokenTrade\""
                << ",\n    \"match_number\": " << msg.matchNumber;
        }
        else if constexpr (std::is_same_v<M, llt::itch::NoiiMessage>)
        {
            oss << ",\n    \"message_name\": \"Noii\""
                << ",\n    \"paired_shares\": " << msg.pairedShares
                << ",\n    \"imbalance_shares\": " << msg.imbalanceShares
                << ",\n    \"imbalance_direction\": " << charToJson(msg.imbalanceDirection)
                << ",\n    \"stock\": " << stringToJson(msg.stockView())
                << ",\n    \"far_price\": " << msg.farPrice
                << ",\n    \"near_price\": " << msg.nearPrice
                << ",\n    \"current_reference_price\": " << msg.currentReferencePrice
                << ",\n    \"cross_type\": " << charToJson(msg.crossType)
                << ",\n    \"price_variation_indicator\": " << charToJson(msg.priceVariationIndicator);
        }

        oss << "\n  }";
        return oss.str();
    }

} // namespace

int main(int argc, char *argv[])
{
    if (argc != 4)
    {
        std::cerr
            << "Usage:\n"
            << "  " << argv[0]
            << " <ITCH BinaryFILE> <message-count> <output.json>\n\n"
            << "Example:\n"
            << "  " << argv[0]
            << " data/itch/01302019.NASDAQ_ITCH50 1000 decoded_messages.json\n";
        return 2;
    }

    const std::string inputPath = argv[1];
    const std::uint64_t maxMessages = std::strtoull(argv[2], nullptr, 10);
    const std::string outputPath = argv[3];

    if (maxMessages == 0)
    {
        std::cerr << "Message count must be greater than zero.\n";
        return 2;
    }

    std::ifstream input(inputPath, std::ios::binary);
    if (!input.is_open())
    {
        std::cerr << "Failed to open input ITCH file: " << inputPath << '\n';
        return 1;
    }

    std::ofstream output(outputPath, std::ios::out | std::ios::trunc);
    if (!output.is_open())
    {
        std::cerr << "Failed to open output JSON file: " << outputPath << '\n';
        return 1;
    }

    std::cout
        << "========================================\n"
        << "      ITCH DECODER JSON DUMP TOOL\n"
        << "========================================\n"
        << "Input file   : " << inputPath << '\n'
        << "Message limit: " << maxMessages << '\n'
        << "Output file  : " << outputPath << '\n'
        << "----------------------------------------\n";

    std::vector<std::uint8_t> buffer;
    buffer.reserve(128);

    std::uint64_t recordsRead = 0;
    std::uint64_t decodedCount = 0;
    std::uint64_t failedCount = 0;
    bool firstEntry = true;

    output << "[\n";

    while (recordsRead < maxMessages && readNextBinaryFileRecord(input, buffer))
    {
        const char rawType = static_cast<char>(buffer[0]);
        const auto dispatched = llt::itch::ItchDispatcher::dispatch(
            buffer.data(),
            buffer.size());

        if (!firstEntry)
        {
            output << ",\n";
        }
        firstEntry = false;

        if (dispatched.has_value())
        {
            const std::string json = std::visit(
                [&](const auto &msg)
                {
                    return messageToJson(recordsRead, rawType, buffer.size(), msg);
                },
                *dispatched);

            output << json;
            ++decodedCount;
        }
        else
        {
            output
                << "  {\n"
                << "    \"index\": " << recordsRead << ",\n"
                << "    \"raw_type\": " << charToJson(rawType) << ",\n"
                << "    \"raw_length\": " << buffer.size() << ",\n"
                << "    \"decoded\": false\n"
                << "  }";
            ++failedCount;
        }

        ++recordsRead;
    }

    output << "\n]\n";

    std::cout
        << "Records read : " << recordsRead << '\n'
        << "Decoded OK   : " << decodedCount << '\n'
        << "Undecoded    : " << failedCount << '\n'
        << "========================================\n";

    return 0;
}
