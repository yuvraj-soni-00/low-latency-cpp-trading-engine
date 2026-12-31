#include <iostream>
#include <string>
#include "matching_engine.hpp"
#include "command_parser.hpp"
#include "order_flow_generator.hpp"
#include "simulation_runner.hpp"
#include "order_book_reporter.hpp"
#include "trade_reporter.hpp"
#include "order_book_snapshot.hpp"
#include "csv_parser.hpp"
#include "replay_runner.hpp"

#include <chrono>
#include <filesystem>
#include <exception>
using namespace trading::simulator;

constexpr std::size_t MAX_SIMULATION_ORDERS = 1'000'000;
constexpr std::size_t MAX_DEPTH = 100;

int main(){
    trading::Engine engine;
    OrderFlowConfig config{};
    OrderFlowGenerator generator{config};
    SimulationRunner runner{generator, engine};
    TradeReporter report(std::cout);
    Orderbookreporter snap_report(std::cout);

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
                report.report_order_result(order_result);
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
                std::size_t s = engine.trading_history().size();
                try {
                    res = runner.run(n);
                }
                catch (const std::overflow_error& e){
                    std::cout << e.what() << std::endl;
                    break;
                }
                std::size_t e = engine.trading_history().size();
                
                if (result.command.reporting == ReportingMode::Verbose) {
                    report.report_trade_range(engine.trading_history(),s,e);
                }
                
                report.report_simulation_result(res);
                break;
            }
            case Commandtype::Best:{
                try{
                   trading::Orderbooksnapshot snapshot = engine.order_book().snapshot(1);
                   snap_report.report_best(snapshot);
                }
                catch (const std::overflow_error& e){
                    std::cout<<e.what()<<std::endl;
                    break;
                }
                break;
            }
            case Commandtype::Book:{
                std::size_t depth = result.command.depth;
                if (depth > MAX_DEPTH){
                    std::cout<<"Book depth limit exceeded."<<std::endl;
                    break;
                }
                try{
                   trading::Orderbooksnapshot snapshot = engine.order_book().snapshot(depth);
                   snap_report.report_snapshot(snapshot);
                }
                catch (const std::overflow_error& e){
                    std::cout<<e.what()<<std::endl;
                    break;
                }
                break;
            }
            case Commandtype::Help:{
                std::cout<<"\nAvailable commands: \n";
                std::cout<<"BUY/SELL <ID> <Price> <Quantity>\n";
                std::cout<<"CANCEL <ID>\n";
                std::cout<<"SIMULATE <Order_Count> [SUMMARY|VERBOSE]\n";
                std::cout << "REPLAY <CSV_FILE_PATH> - Replay market events from CSV\n";
                std::cout<<"BEST\n";
                std::cout<<"BOOK [Depth]\n";
                std::cout<<"HELP\n";
                std::cout<<"EXIT\n"<<std::endl;
                break;
            }
            case Commandtype::Exit:{
                std::cout<<"Exiting simulator."<<std::endl;
                return 0;
            }
            case Commandtype::Replay: {
                using Clock = std::chrono::steady_clock;
                using Milliseconds = std::chrono::duration<double, std::milli>;

                bool replay_started = false;

                try {

                    const std::filesystem::path path(
                        result.command.file_path
                    );

                    // Measure CSV loading and validation
                    const auto parsing_start = Clock::now();
                    CsvParser pr;

                    auto events = pr.load_csv(path);

                    const auto parsing_end = Clock::now();

                    const Milliseconds parsing_duration =
                        parsing_end - parsing_start;

                    std::cout << "CSV loaded successfully.\n"
                            << "Events loaded: " << events.size()
                            << '\n';

                    // Execute market replay
                    trading::simulator::ReplayRunner replay_runner(engine);

                    replay_started = true;

                    auto replay_result = replay_runner.run(events);

                    // Report replay statistics
                    report.report_replay_result(replay_result);

                    const Milliseconds replay_duration =
                        replay_result.elapsed;

                    const auto combined_duration =
                        parsing_duration + replay_duration;

                    std::cout << "\nReplay pipeline metrics:\n"
                            << "CSV parsing time: "
                            << parsing_duration.count() << " ms\n"

                            << "Replay execution time: "
                            << replay_duration.count() << " ms\n"

                            << "Combined duration: "
                            << combined_duration.count() << " ms\n";
                }
                catch (const std::exception& e) {

                    std::cerr << "Replay failed: "
                            << e.what() << '\n';

                    if (replay_started) {
                        std::cerr
                            << "Warning: Engine state may have changed.\n";
                    }
                }

                break;
            }
        }

    }
}
