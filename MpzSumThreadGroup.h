#pragma once
#include <vector>
#include <thread>
#include <queue>
#include <atomic>
#include <functional>
#include <stdexcept>

// 极简线程组：每个线程一个专属队列，无全局锁，无死锁
class MpzSumThreadGroup {
public:
	static MpzSumThreadGroup& GetInstance();

	// 提交任务：按线程索引分发到专属队列（无锁）
	void SubmitTask(size_t threadIdx, std::function<void()> task);

	// 等待所有任务完成（极简：轮询计数，无条件变量）
	void WaitAllDone();

	// 获取线程数（用于任务分发）
	inline size_t GetThreadNum() const
	{
		return workers.size();
	}

	// 禁止拷贝
	MpzSumThreadGroup(const MpzSumThreadGroup&) = delete;
	MpzSumThreadGroup(const MpzSumThreadGroup&&) = delete;
	MpzSumThreadGroup& operator=(const MpzSumThreadGroup&) = delete;
	MpzSumThreadGroup& operator=(const MpzSumThreadGroup&&) = delete;

private:
	// 每个线程的专属队列
	std::vector<std::queue<std::function<void()>>> workerQueues;
	std::vector<std::thread> workers;
	std::atomic<bool> stopFlag{ false };
	std::atomic<size_t> taskCount{ 0 };

	// 私有构造：创建线程+专属队列
	MpzSumThreadGroup();

	// 析构：极简，无死锁
	~MpzSumThreadGroup();
};