#include "command_parser.hpp"
#include <charconv>
#include <sstream>
#include <cctype>
#include <system_error>
namespace trading::simulator{
    Parseresult make_error(const std::string& msg){
        Parseresult result;
        result.error=msg;
        return result;
    }


    template <typename Integer>
    bool parse_integer(const std::string& text, Integer& value){
        auto result = std::from_chars(text.data(),
        text.data()+text.size(),
        value
    );

        return result.ec == std::errc{} && result.ptr == text.data()+text.size();
    }

    Parseresult parse_command(const std::string& cmd){
        std::istringstream stream(cmd);

        std::string action;

        if (!(stream>>action)){
            return make_error("No command passed");
        }
        
        for (char& ch : action){
            ch = static_cast<char>(
                std::toupper(static_cast<unsigned char>(ch))
            );
        }

        if (action == "HELP"){

            std::string extra;

            if (stream>>extra){
                return make_error("Help does not accept arguments");
            }

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::Help;
            return result;
        }

        if (action == "EXIT"){

            std::string extra;

            if (stream>>extra){
                return make_error("EXIT does not accept arguments");
            }

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::Exit;

            return result;
        }

        if (action == "BUY" || action == "SELL"){
            std::string orderId_text;
            std::string price_text;
            std::string quantity_text;

            std::string extra;

            if (!(stream>>orderId_text>>price_text>>quantity_text)){
                return make_error("Order format: BUY/SELL <ID> <Price> <Quantity>");
            }

            if (stream>>extra) return make_error("Too many arguments");

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::PlaceOrder;

            if (action == "BUY") result.command.order.side = Side::Buy;
            else result.command.order.side = Side::Sell;
            
            OrderId orderId{};
            Price price{};
            Quantity quantity{};

            if (parse_integer(orderId_text, orderId)){
                result.command.order.orderid = orderId;
            }
            else return make_error("Invalid Order Id");

            if (parse_integer(price_text, price)){
                result.command.order.price = price;
            }
            else return make_error("Invalid Price");

            if (parse_integer(quantity_text, quantity)){
                result.command.order.quantity = quantity;
            }
            else return make_error("Invalid Quantity");

            return result;
        }

        if (action == "CANCEL"){
            std::string orderid_text;
            std::string extra;

            if (!(stream>>orderid_text)) return make_error("Missing argument: Order Id");

            if (stream>>extra) return make_error("Too many arguments");

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::CancelOrder;

            OrderId orderid{};

            if (!parse_integer(orderid_text, orderid)) return make_error("Invalid Order Id");

            result.command.orderId = orderid;

            return result;
        
        }

        if(action=="SIMULATE"){
            std::string ordercount_text;
            std::string extra;
            std::string reportingmode;

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::Simulate;
            result.command.reporting = ReportingMode::Summary;

            if (!(stream>>ordercount_text)) return make_error("Missing arguments");
            std::size_t ordercount;
            if (!parse_integer(ordercount_text, ordercount)) return make_error("Invalid Order count");
            
            result.command.order_count = ordercount;

            if (stream>>reportingmode){
                for (char& ch : reportingmode){
                    ch = static_cast<char>(
                        std::toupper(static_cast<unsigned char>(ch))
                    );
                }
                if (reportingmode=="VERBOSE"){
                    result.command.reporting = ReportingMode::Verbose;
                }
                else if (reportingmode != "SUMMARY") return make_error("Invalid Reporting mode");
            }

            if (stream>>extra) return make_error("Too many arguments");

            return result;
        }

        if (action == "BOOK"){
            std::string depth_string;
            std::string extra;

            std::size_t depth;

            Parseresult result;
            result.success=true;
            result.command.commandtype = Commandtype::Book;

            if (stream>>depth_string){
                if(!parse_integer(depth_string, depth)){
                    return make_error("Invalid argument");   
                }
                if (depth == 0) return make_error("Invalid depth");
                result.command.depth = depth;
            }
            else result.command.depth = 5;
            if (stream>>extra) return make_error("Too many arguments");

            return result;
        }

        if (action == "BEST"){
            std::string extra;

            if (stream>>extra) return make_error("Too many arguments");

            Parseresult result;
            result.success = true;
            result.command.commandtype = Commandtype::Best;

            return result;
        }
        if (action == "REPLAY") {

            std::string path;

            std::getline(stream >> std::ws, path);

            if (path.empty()) {
                return make_error("Missing CSV file path");
            }

            // Remove trailing whitespace
            path.erase(path.find_last_not_of(" \t\r\n") + 1);

            // Support quoted file paths
            if (path.front() == '"') {

                if (path.size() < 2 || path.back() != '"') {
                    return make_error("Invalid quoted file path");
                }

                path = path.substr(1, path.size() - 2);
            }

            if (path.empty() || path.find('"') != std::string::npos) {
                return make_error("Invalid CSV file path");
            }

            Parseresult parsed{};

            parsed.success = true;
            parsed.command.commandtype = Commandtype::Replay;
            parsed.command.file_path = path;

            return parsed;
        }

        return make_error("Invalid command");
    }
}