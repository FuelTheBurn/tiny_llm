#pragma once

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