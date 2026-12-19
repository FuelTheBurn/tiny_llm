//just do ./build/main
#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <thread>
#include <iostream>
#include <string>
#include <thread>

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
    void push(std::function<void()> const& val) {
        {
            std::lock_guard<std::mutex> queue_lock{_queue_mutex};
            _queue.push(val);
        }
        _not_empty.notify_one();
    }
    void consume() {
        std::function<void()> task;
    
        std::unique_lock<std::mutex> queue_lock{_queue_mutex};
        /*
        atomic does not work here because it runs into the antipattern of
        check(false) -> becomes true -> notify -> sleeps. Easiest fix would be to do check(false) -> becomes true never happens, aka use a mutex
        a pattern where atomics do work are
        check(false) -> becomes true -> is guaranteed to have a next time so it will check(true)
        */
        _not_empty.wait(queue_lock, [&]{return (_queue.size() > 0 || _done); });
        if(_queue.empty()) return;
        task = std::move(_queue.front());
        _queue.pop();
        queue_lock.unlock();
        task();
        return;
    }
    void repeatedly_consume() { //does not require lock because it changes an atomic
        while(!_done) {
            consume();
        }
    }
    void no_more_pushes() {
        _done = true;
        _not_empty.notify_all();
    }
private:
    std::queue<std::function<void()>> _queue;
    std::condition_variable _not_empty;
    bool _done = false;
    std::mutex _queue_mutex;
};


auto add = [](int a, int b){ std::cout << a + b << std::endl; };
auto mult = [](int a, int b){ std::cout << a * b << std::endl; };
auto say = [](std::string s){std::cout << s << std::endl; };

int main() {
    TsQueue tsqueue;
    tsqueue.push([](){add(1, 2); });
    tsqueue.push([](){mult(1, 2); });
    tsqueue.push([](){say("hello"); });
    tsqueue.consume();
    tsqueue.consume();
    tsqueue.consume();
    
    std::thread t([&]{
        tsqueue.consume();
    });
    
    tsqueue.push([](){say("hello"); });

    t.join();

    std::function<void()> f = [](){add(1, 2);};
    f();

    std::vector<std::thread> threads;
    for(int i = 0; i < 8; i++) {
        threads.push_back(std::thread([&]{
            while(true) {
                tsqueue.consume();
            }
        }));
    }
    

    return 0;
}