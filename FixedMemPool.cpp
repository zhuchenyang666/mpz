#include "FixedMemPool.h"
#include <iomanip>
#include <iostream>
//单例构造
FixedMemPool& FixedMemPool::Instance()
{
	static FixedMemPool pool;
	return pool;
}

//唯一构造函数
FixedMemPool::FixedMemPool(size_t per_data_size, size_t count)
	:per_block_size(per_data_size), total_block_count(count), remain_block_count(count), free_list(nullptr), mem_header(nullptr)
{
	//初始化轻量互斥锁
	InitializeCriticalSection(&mtx);
	//per_block_size内存对齐 仅支持2次幂
	per_block_size = ((per_block_size + PTR_SIZE - 1) & ~(PTR_SIZE - 1)) + PTR_SIZE;
	//最小2048B 即2KB
	per_block_size = per_block_size < 2048 ? 2048 : per_block_size;

	//最小1024块
	total_block_count = total_block_count < 1024 ? 1024 : total_block_count;
	////per_block_size内存对齐 通用法
	//per_block_size = (per_block_size + PTR_SIZE - 1) / PTR_SIZE * PTR_SIZE;
	//一小块是必须靠齐 包含了地址+数据 (4+1020)x86  或者(8+1016)x64
	//1.先从简单的固定1024B一小块设计x64 地址8B 数据1016字节

	//2.直接分配per_block_size * total_block_count字节连续空间 后续可以一次性释放
	mem_header = free_list = new BYTE[per_block_size * total_block_count]{ 0 };
	//mem_header = free_list = ::operator new(per_block_size * total_block_count);

	//3.填入隐式链表信息
	MarkVirtualList();
}

//析构函数 直接从内存池header指针 一次性释放
FixedMemPool::~FixedMemPool()
{
	if (mem_header)
	{
		delete[] mem_header;
		mem_header = free_list = nullptr;
	}
}

//分配块
void* FixedMemPool::Allocate()
{
	//std::lock_guard<std::recursive_mutex> lock(mtx);
	//1.无块可用则 (拒绝扩容 直接返回nullptr 就模拟malloc分配失败 内存不够了 在我这里是内存池不够了)
	if (remain_block_count == 0) { return nullptr; }

	//手动上锁
	EnterCriticalSection(&mtx);
	//2.取当前首小块
	//一小块1024B 至少1016B数据区足够用了
	BYTE* use_addr_block = (BYTE*)free_list;
	//3.free_list移动到下一块虚地址块
	free_list = *(void**)free_list;
	//当前块虚地址内容清0 以最小的代价减少外界的越界访问
	*(void**)use_addr_block = 0;
	//4.跳过虚地址取数据区
	BYTE* use_data_block = use_addr_block + PTR_SIZE;
	//剩余块数-1
	remain_block_count--;
	//剩余块数为0 free_list滞空
	if (remain_block_count == 0) { free_list = nullptr; }
	//返回数据区给用户
	//std::cout << "取块地址:" << std::setw(PTR_SIZE * 2) << std::setfill('0') << (size_t)use_addr_block << std::endl;
	//手动下锁
	LeaveCriticalSection(&mtx);

	return use_data_block;
	//调用结束 自动释放锁
}

//回收块
void FixedMemPool::DeAllocate(void* used_data_block)
{
	//无效块 无需回收
	if (used_data_block == nullptr) { return; }
	BYTE* use_data_block = (BYTE*)used_data_block;
	//数据块清0
	memset(use_data_block, 0, per_block_size - PTR_SIZE);
	//手动上锁
	EnterCriticalSection(&mtx);
	//std::lock_guard<std::recursive_mutex> lock(mtx);
	//从数据区偏移到虚地址区
	BYTE* use_addr_block = use_data_block - PTR_SIZE;
	//填充use_data_blcok块虚地址区为free_list
	*(void**)use_addr_block = free_list;
	//跟新首指针
	free_list = use_addr_block;
	//剩余块数+1
	remain_block_count++;
	//std::cout << "回收块地址:" << std::setw(PTR_SIZE * 2) << std::setfill('0') << (size_t)use_addr_block << std::endl;
	//手动下锁
	LeaveCriticalSection(&mtx);
}

size_t FixedMemPool::getPerBlockSize() const
{
	return per_block_size;
}

//写入虚拟地址
void FixedMemPool::MarkVirtualList() const
{
	//实际数据区大小
	size_t per_data_size = per_block_size - PTR_SIZE;
	//迭代指针
	BYTE* cur = (BYTE*)free_list;

	for (size_t i = 0; i < total_block_count - 1; i++)
	{
		//写入下一块的虚地址
		*(void**)cur = cur + per_block_size;
		//跳过一小块的内存空间
		cur += per_block_size;
	}
	*(void**)cur = 0;

	//打印一下分配信息
	//ShowVirtualList();
}

void FixedMemPool::ShowVirtualList() const
{
	std::cout << "=======================================================================" << std::endl;
	std::cout << std::hex << std::uppercase;
	std::cout << "总块数量:0x" << total_block_count << ",剩余块数量:0x" << remain_block_count << std::endl;
	std::cout << "每小块大小:0x" << per_block_size << std::endl;
	std::cout << "分配的mem_header首地址:" << std::setw(PTR_SIZE * 2) << std::setfill('0') << (size_t)mem_header << std::endl;
	BYTE* cur = (BYTE*)mem_header;
	std::cout << "测试前4块虚地址填写:" << std::endl;
	for (size_t i = 0; i < 4; i++)
	{
		std::cout << std::setw(PTR_SIZE * 2) << std::setfill('0') << *(void**)cur << " ";
		cur += per_block_size;
	}
	std::cout << "\n=======================================================================" << std::endl;

	// 构造函数末尾加这3行
	std::cout << std::dec;
}
