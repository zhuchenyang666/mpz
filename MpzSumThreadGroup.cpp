#include "MpzSumThreadGroup.h"

MpzSumThreadGroup& MpzSumThreadGroup::GetInstance()
{
	static MpzSumThreadGroup ins;
	return ins;
}

// 提交任务：按线程索引分发到专属队列（无锁）
void MpzSumThreadGroup::SubmitTask(size_t threadIdx, std::function<void()> task) {
	if (!task || stopFlag || threadIdx >= workerQueues.size()) { return; }
	workerQueues[threadIdx].push(std::move(task));
	taskCount.fetch_add(1);
}

// 等待所有任务完成（极简：轮询计数，无条件变量）
void MpzSumThreadGroup::WaitAllDone()
{
	while (taskCount > 0 && !stopFlag)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
}

// 私有构造：创建线程+专属队列
MpzSumThreadGroup::MpzSumThreadGroup()
{
	size_t threadNum = std::thread::hardware_concurrency() / 2;
	if (threadNum < 4) { threadNum = 4; }

	// 初始化每个线程的专属队列
	workerQueues.resize(threadNum);
	workers.reserve(threadNum);

	// 创建线程：每个线程只处理自己的队列
	for (size_t i = 0; i < threadNum; i++)
	{
		workers.emplace_back([this, i]()
			{
				while (!stopFlag)
				{
					std::function<void()> task;
					// 直接取取自己队列的任务 不需要互斥争抢一把锁
					if (!workerQueues[i].empty())
					{
						task = std::move(workerQueues[i].front());
						workerQueues[i].pop();
						// 执行任务
						try { task(); }
						catch (...) {}
						taskCount.fetch_sub(1);
					}
					else
					{
						// 队列为空时小睡，避免空转占用CPU
						std::this_thread::sleep_for(std::chrono::milliseconds(1));
					}
				}
				// 析构时清理剩余任务
				while (!workerQueues[i].empty())
				{
					workerQueues[i].pop();
					taskCount.fetch_sub(1);
				}
			});
	}
}

// 析构：极简，无死锁
inline MpzSumThreadGroup::~MpzSumThreadGroup()
{
	stopFlag = true;
	// 等待所有线程退出
	for (auto& th : workers)
	{
		if (th.joinable()) { th.join(); }
	}
	workers.clear();
	workerQueues.clear();
}
