#include <iostream>
#include <queue>
#include <thread>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <chrono>

enum ParamMode {
    USE_PREV_RESULT,
    USE_INITIAL,
    USE_FIXED
};

struct TaskInfo {
    std::function<int(int)> func;
    ParamMode mode;
    int fixed_value; // 若mode为USE_FIXED时用
};

class TaskQueue {
public:
    void push(const TaskInfo& task) {
        std::lock_guard<std::mutex> lock(mtx_);
        tasks_.push(task);
        cv_.notify_one();
    }

    bool pop(TaskInfo& task) {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this]{ return !tasks_.empty() || done_; });
        if (tasks_.empty())
            return false;
        task = tasks_.front();
        tasks_.pop();
        return true;
    }

    void done() {
        std::lock_guard<std::mutex> lock(mtx_);
        done_ = true;
        cv_.notify_all();
    }

private:
    std::queue<TaskInfo> tasks_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool done_ = false;
};

void worker(TaskQueue& queue, int initial_param) {
    int prev_result = initial_param;
    TaskInfo task;
    while (queue.pop(task)) {
        int param;
        if (task.mode == USE_PREV_RESULT)
            param = prev_result;
        else if (task.mode == USE_INITIAL)
            param = initial_param;
        else
            param = task.fixed_value;

        std::cout << "Executing task with param: " << param << std::endl;
        prev_result = task.func(param);
        std::cout << "Task result: " << prev_result << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    std::cout << "Worker finished." << std::endl;
}

int main() {
    TaskQueue queue;

    // 任务1：用初始参数
    queue.push(TaskInfo{
        [](int x) -> int { std::cout << "  [Task1] x*2\n"; return x * 2; },
        USE_INITIAL, 0
    });

    // 任务2：用上一个任务的结果
    queue.push(TaskInfo{
        [](int x) -> int { std::cout << "  [Task2] x+10\n"; return x + 10; },
        USE_PREV_RESULT, 0
    });

    // 任务3：用固定的参数42
    queue.push(TaskInfo{
        [](int x) -> int { std::cout << "  [Task3] x-3\n"; return x - 3; },
        USE_FIXED, 42
    });

    // 任务4：用上一个任务的结果
    queue.push(TaskInfo{
        [](int x) -> int { std::cout << "  [Task4] x/2\n"; return x / 2; },
        USE_PREV_RESULT, 0
    });

    std::thread t(worker, std::ref(queue), 5); // 初始参数为5
    queue.done();
    t.join();

    return 0;
}
