// ready: a worker prepares some data, then sets a flag; main waits for the
// flag and prints the data.
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

namespace {
bool ready = false;
std::string data;
} // namespace

int main() {
    std::jthread worker([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));  // some work
        data = "prepared by the worker";
        ready = true;
    });
    while (!ready) {
        // wait
    }
    std::cout << data << '\n';
}
