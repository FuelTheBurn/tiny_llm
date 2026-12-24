//just do ./build/main
#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <thread>
#include <iostream>
#include <string>
#include <thread>
#include <future>
#include <cassert>
#include <stdexcept>
#include <random>
#include <chrono>

//#template<typename T>

// type erasure
// std::function<int(int, int)> op;

// struct Task{
//     std::function<int(int, int)> f; //a function wrapper for callables with the signature int(int, int)
//     int a;
//     int b;
// };

#include "tsqueue.h"
#include "tensor.h"

auto add = [](int a, int b){ std::cout << a + b << std::endl; };
auto mult = [](int a, int b){ std::cout << a * b << std::endl; };
auto say = [](std::string s){std::cout << s << std::endl; };

auto adder = [](int a, int b){ return a + b; };

int main() {
    TsQueue tsqueue(8);

    tsqueue.push([](){mult(1, 2); });
    tsqueue.push([](){say("hello"); });
    tsqueue.push([](){say("hello"); });

    std::function<void()> f = [](){add(1, 2);}; //this works for copyable lambdas, but not non-copyable lambdas
    f();

    std::vector<std::future<uint64_t>> answers(1000);

    for(uint64_t i = 0; i < 1000; i++) {
        std::shared_ptr<std::promise<uint64_t>> promise_ptr = std::make_shared<std::promise<uint64_t>>(); //make shared constructs in place on the heap
        
        answers[i] = promise_ptr->get_future(); //shares the shared struct
        //the lambda needs to have a std::shared_pointer so it stays copyable so it can bind to std::function<void()>
        tsqueue.push([p = std::move(promise_ptr), i]() { //lamdas are const functions by default, a const function promises not to modify any of the member variables 
            p->set_value(i);
        });
    }

    auto f1 = tsqueue.submit(adder, 1, 2);          // f1 is std::future<int>
    auto f2 = tsqueue.submit([]{ return "hi"; }); // f2 is std::future<const char*>
    
    f1.get();

    auto f3 = tsqueue.submit([]() -> int { throw std::runtime_error("throwing error in a task"); });

    std::cout << "kill the queue" << std::endl;
    tsqueue.no_more_pushes();

    try {
        std::shared_ptr<std::promise<uint64_t>> promise_ptr = std::make_shared<std::promise<uint64_t>>(); //make shared constructs in place on the heap
        
        std::future<uint64_t> future = promise_ptr->get_future(); //shares the shared struct
        //the lambda needs to have a std::shared_pointer so it stays copyable so it can bind to std::function<void()>
        tsqueue.push([p = std::move(promise_ptr)]() { //lamdas are const functions by default, a const function promises not to modify any of the member variables 
            p->set_value(0);
        });
        //even though future falls out of scope, the promise calculation will still always run
    }
    catch (const std::exception& e) {
        std::cout << "caught exception " << e.what() <<std::endl;
    }

    uint64_t tot = 0;

    for(uint64_t i = 0; i < 1000; i++) {
        tot += answers[i].get();
    }
    
    std::cout << "tot: "<< tot << std::endl;
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

    Tensor A(512, 512);
    for(size_t i = 0; i < A.rows(); i++) {
        for(size_t j = 0; j < A.cols(); j++) {
            A.at(i, j) = dist(rng);
        }
    }

    Tensor B(512, 1024);
    for(size_t i = 0; i < B.rows(); i++) {
        for(size_t j = 0; j < B.cols(); j++) {
            B.at(i, j) = dist(rng);
        }
    }

    auto start = std::chrono::steady_clock::now();
    

    Tensor C = A.matmul(B);
    float checksum = 0;
    for(size_t i = 0; i < C.rows(); i++) {
        for(size_t j = 0; j < C.cols(); j++) {
            checksum += C.at(i,j);
            //std::cout << C.at(i, j) << " ";
        }
        //std::cout << std::endl;
    }



    auto end = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::cout << "checksum: " << checksum << std::endl;
    std::cout << "matmul took: "<< ms << "ms" << std::endl;

    

    return 0;
} //tsqueue destructor calling join on all the threads gets called