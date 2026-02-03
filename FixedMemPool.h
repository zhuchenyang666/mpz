#pragma once
#include<Windows.h>
//用预处理宏 隔绝重复定义别名
#ifndef _BYTE_DEFINED
typedef unsigned char BYTE;
#define _BYTE_DEFINED 
#endif

#ifndef _UINT8_DEFINED
typedef unsigned char UINT8;
#define _UINT8_DEFINED
#endif

#ifndef _UINT32_DEFINED
typedef unsigned int UINT32;
#define _UINT32_DEFINED
#endif

#ifndef _INT64_DEFINED
typedef long long INT64;
#define _INT64_DEFINED
#endif

#ifndef _UINT64_DEFINED
typedef unsigned long long UINT64;
#define _UINT64_DEFINED
#endif

#undef PTR_SIZE
#ifdef _WIN64
#define PTR_SIZE 8
#elif defined _WIN32
#define PTR_SIZE 4 
#else
#define PTR_SIZE sizeof(void*)
#endif

class FixedMemPool
{
public:
	//单例构造
	static FixedMemPool& Instance();

	//分配块
	void* Allocate();

	//回收块
	void DeAllocate(void* used_data_block);

	//获取每一块的大小
	size_t getPerBlockSize()const;
private:

	//每一块的大小
	size_t per_block_size;
	//总块数 会动态扩容
	size_t total_block_count;
	//剩余块数
	size_t remain_block_count;
	//隐式链表
	void* free_list;
	//内存池首指针
	void* mem_header;
	//多线程互斥锁 Windows轻量锁
	CRITICAL_SECTION mtx;
	//唯一构造函数
	FixedMemPool(size_t per_data_size = 10240, size_t count = 2048);

	//禁止拷贝赋值
	FixedMemPool(const FixedMemPool&) = delete;
	FixedMemPool(FixedMemPool&&) = delete;
	FixedMemPool& operator =(const FixedMemPool&) = delete;
	FixedMemPool& operator =(FixedMemPool&&) = delete;

	//析构函数 直接从内存池header指针 一次性释放
	~FixedMemPool();

	void MarkVirtualList() const;

	void ShowVirtualList() const;
};
