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

//#template<typename T>

// type erasure
// std::function<int(int, int)> op;

// struct Task{
//     std::function<int(int, int)> f; //a function wrapper for callables with the signature int(int, int)
//     int a;
//     int b;
// };

class TsQueue
{
public:
    TsQueue(size_t n) {
        for (size_t i = 0; i < n; i++) {
            _threads.emplace_back(std::thread([&]{
                repeatedly_consume();
            }));
        }
    }
    ~TsQueue() {
        no_more_pushes();
        for(auto& thread : _threads) {
            thread.join();
        }
    }
    void push(std::function<void()> const& val) {
        {
            std::lock_guard<std::mutex> queue_lock{_queue_mutex};
            if(_done) {
                throw std::runtime_error("push called after queue _done set to true");
            }
            _queue.push(val);
        }
        _not_empty.notify_one();
    }
    template<typename F, typename... Args> //... before declares a pack
    auto submit(F&& f, Args&&... args) { //... after expands it
        using R = std::invoke_result_t<F, Args...>;

        std::shared_ptr<std::promise<R>> promise_ptr = std::make_shared<std::promise<R>>();
        std::future<R> future = promise_ptr -> get_future();
        push([func = f, ...arguments = std::forward<Args>(args), p = std::move(promise_ptr)](){
            try{
                if constexpr(std::is_void_v<R>) { //all types get deduced at compile time
                    func(arguments...);
                    p->set_value(); //void function still has promise and future, its useful because .get() will block until the task has finished
                }
                else{
                    p->set_value(func(arguments...)); //its p->set_value and not like future.set_value because p is the writer
                }
            } catch(...) {
                p->set_exception(std::current_exception());
            }
        });
        return future;
    }
    bool consume() {
        std::function<void()> task;
    
        std::unique_lock<std::mutex> queue_lock{_queue_mutex};
        /*
        atomic does not work here because it runs into the antipattern of
        check(false) -> becomes true -> notify -> sleeps. Easiest fix would be to do check(false) -> becomes true never happens, aka use a mutex
        a pattern where atomics do work are
        check(false) -> becomes true -> is guaranteed to have a next time so it will check(true)
        */


        _not_empty.wait(queue_lock, [&]{return (_queue.size() > 0 || _done); });
        if(_queue.empty()) return false;
        task = std::move(_queue.front());
        _queue.pop();
        queue_lock.unlock();
        task();

        
        return true;
    }
    void repeatedly_consume() {
        while(consume()) {

        }
    }
    void no_more_pushes() {
        {
            std::lock_guard<std::mutex> queue_lock(_queue_mutex);
            _done = true;
        }
        _not_empty.notify_all();
    }
private:
    std::queue<std::function<void()>> _queue;
    std::condition_variable _not_empty;
    bool _done = false;
    std::mutex _queue_mutex;
    std::vector<std::thread> _threads;
};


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

    return 0;
} //tsqueue destructor calling join on all the threads gets called