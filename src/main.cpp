#include <cstdio>
#include <iostream>
#include <limits>
#include <string>
#include "order_book.hpp"
#include "matching_engine.hpp"
#include "command_parser.hpp"
#include "order_flow_generator.hpp"
#include "simulation_runner.hpp"
using namespace trading::simulator;

constexpr std::size_t MAX_SIMULATION_ORDERS = 1'000'000;

int main(){
    trading::Engine engine;
    OrderFlowConfig config{};
    OrderFlowGenerator generator{config};
    SimulationRunner runner{generator, engine};
    std::cout << "\n================================\n";
    std::cout << "     C++ TRADING SIMULATOR\n";
    std::cout << "================================\n";
    std::cout << "Type HELP to see available commands.\n\n";

    while(true){

        std::cout<<"> ";
        std::string input{};
        if (!std::getline(std::cin, input)) break;

        Parseresult result;
        result = parse_command(input);

        if (result.success == false){
            std::cout<<result.error<<std::endl;
            continue;
        }

        switch(result.command.commandtype){
            case Commandtype::PlaceOrder:{
                trading::Orderprocessingresult order_result = engine.process_order(result.command.order);
                if (!order_result.accepted){
                    std::cout<<"Order rejected by Engine."<<std::endl;
                    break;
                }

                std::cout<<order_result.trades.size()<<" Trades were executed.\n\n";
                for (auto& i : order_result.trades){
                    std::cout<<"Trade:\n";
                    std::cout<<"Buy Order ID: "<<i.buy_order_Id<<"\n";
                    std::cout<<"Sell Order ID: "<<i.ask_order_Id<<"\n";
                    std::cout<<"Execution price: "<<i.price<<"\n";
                    std::cout<<"Quantity: "<<i.quantity<<"\n\n";
                }
                std::cout<<"Remaining incoming quantity: "<<order_result.remaining_quantity<<"\n\n";
                break;
            }
            case Commandtype::CancelOrder:{
                if(!engine.cancel_order(result.command.orderId)){
                    std::cout<<"Order not found."<<"\n";
                    break;
                };
                std::cout<<"Order cancelled successfully.\n";
                break;
            }
            case Commandtype::Simulate:{
                std::size_t n = result.command.order_count;
                if (n>MAX_SIMULATION_ORDERS){
                    std::cout<<"Order limit exceeded."<<std::endl;
                    break;
                }
                SimulationResult res;
                try {
                    res = runner.run(n);
                }
                catch (const std::overflow_error& e){
                    std::cout << e.what() << std::endl;
                    break;
                }
                std::cout<<"Simulation completed.\n";
                std::cout<<"Total Orders: "<<res.total_orders<<"\n";
                std::cout<<"Accepted Orders: "<<res.accepted_orders<<"\n";
                std::cout<<"Rejected Orders: "<<res.rejected_orders<<"\n";
                std::cout<<"Total Trades: "<<res.total_trades<<"\n";
                break;
            }
            case Commandtype::Help:{
                std::cout<<"\nAvailable commands: \n";
                std::cout<<"BUY/SELL <ID> <Price> <Quantity>\n";
                std::cout<<"CANCEL <ID>\n";
                std::cout<<"SIMULATE <Order_Count>\n";
                std::cout<<"HELP\n";
                std::cout<<"EXIT\n"<<std::endl;
                break;
            }
            case Commandtype::Exit:{
                std::cout<<"Exiting simulator."<<std::endl;
                return 0;
            }
        }

    }
}
