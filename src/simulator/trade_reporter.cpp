#include "trade_reporter.hpp"

namespace trading::simulator{

    TradeReporter::TradeReporter(std::ostream& o) : out_(o) {}

    void TradeReporter::report_trade(const trade& trade) const{
        out_<<"TRADE | "<<"BUY="<<trade.buy_order_Id<<" | "
        <<"SELL="<<trade.ask_order_Id<<" | "<<"PRICE="<<trade.price<<" | "
        <<"QTY="<<trade.quantity<<"\n";
    }

    void TradeReporter::report_order_result(const Orderprocessingresult& result) const{
        if (result.accepted){
            std::size_t size=result.trades.size();
            out_<<"Order accepted.\n"<<"Trades executed: "<<size<<"\n";
            for (const auto& i : result.trades) report_trade(i);
            out_<<"Remaining quantity: "<<result.remaining_quantity<<"\n";
            return;
        }
        out_<<"Order rejected by Engine."<<"\n";
        return;
    }

    void TradeReporter::report_simulation_result(const SimulationResult& result) const{
        out_<<"Simulation completed."<<"\n"<<"Total orders: "<<result.total_orders<<"\n"
        <<"Accepted orders: "<<result.accepted_orders<<"\n"
        <<"Rejected orders: "<<result.rejected_orders<<"\n"
        <<"Total trades: "<<result.total_trades<<"\n";
    }

    void TradeReporter::report_trade_range(const std::vector<trade>& history, std::size_t s, std::size_t e) const{
        if (s>e){
            throw std::invalid_argument("Invalid index");
        }

        if (e>history.size()){
            throw std::out_of_range("Trade range end exceeds history size");
        }
        
        for (auto i=s; i<e; i++)report_trade(history[i]);
        return;
    }
    
}