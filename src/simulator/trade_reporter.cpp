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
        if (result.total_traded_volume){
            out_<<"Total trade volume: "<<*result.total_traded_volume<<"\n";
        }
        else out_<<"Total trade volume: N/A\n";
        if (result.total_orders == 0){
            out_<<"Acceptance rate: N/A\n";
            out_<<"Rejection rate: N/A\n";
            out_<<"Trade per order: N/A\n";
        } else {
            out_<<"Acceptance rate: "<<(static_cast<double>(result.accepted_orders)/result.total_orders)*100.00<<"%\n";
            out_<<"Rejection rate: "<<(static_cast<double>(result.rejected_orders)/result.total_orders)*100.00<<"%\n";
            out_<<"Trades per order: "<<static_cast<double>(result.total_trades)/result.total_orders<<"\n";
        }
        if (result.total_trades == 0 || !result.total_traded_volume){
            out_<<"Average trade quantity: N/A\n";
        } else {
            out_<<"Average trade quantity: "<<static_cast<double>(*result.total_traded_volume)/result.total_trades<<"\n";
        }

        std::chrono::duration<double> seconds = result.elapsed;
        std::chrono::duration<double, std::milli> ms = result.elapsed;

        out_<<"\nPerformance metrics:\n"
        <<"Execution time: "<< ms.count()<<" ms\n";
        if (result.elapsed.count()==0 || result.total_orders==0){
            out_<<"Order throughput: N/A\n";
        }
        else{
            out_<<"Order throughput: "<< result.total_orders/seconds.count() <<" orders/sec\n";
        }
        if (result.elapsed.count()==0){
            out_<<"Trade throughput: N/A\n\n";
        }
        else{
            out_<<"Trade throughput: "<< result.total_trades/seconds.count() <<" trades/sec\n\n";
        }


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