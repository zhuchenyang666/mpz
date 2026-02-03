#pragma once
#include"FixedMemPool.h"
#include<iostream>
//分配器的固定模版
template<typename _Ty>
class MpzAllocator
{
public:
	// ===================== C++分配器必选类型定义（标准要求）=====================
	using value_type = _Ty;				// 分配的元素类型（核心，不可缺）
	using pointer = _Ty*;				// 元素指针
	using const_pointer = const _Ty*;	// 常量元素指针
	using reference = _Ty&;				// 元素引用
	using const_reference = const _Ty&;	// 常量元素引用
	using size_type = size_t;			// 大小类型
	using difference_type = ptrdiff_t;	// 指针差值类型

	//默认构造
	MpzAllocator() = default;

	//构造
	MpzAllocator(const MpzAllocator& other) = default;
	MpzAllocator(MpzAllocator&& other) = default;
	MpzAllocator& operator = (const MpzAllocator& other) = default;
	MpzAllocator& operator = (MpzAllocator&& other) = default;
	~MpzAllocator() = default;

	//自定义分配 只会分配一整固定大小块
	_Ty* allocate(size_type n, const void*)
	{
		return allocate(n);
	}

	//自定义分配 只会分配一整固定大小块
	_Ty* allocate(size_type n)
	{
		void* _Ptr = FixedMemPool::Instance().Allocate();
		if (_Ptr == nullptr) { throw std::bad_alloc(); }
		return static_cast<_Ty*>(_Ptr);
	}

	//自定义回收 但不释放
	void deallocate(_Ty* const _Ptr, size_type _Count)
	{
		if (_Ptr == nullptr) { return; }
		FixedMemPool::Instance().DeAllocate(static_cast<void*>(_Ptr));
	}

	// 模板重绑定：支持不同类型间的分配器重绑定（比如vector的迭代器/内部临时对象）
	template <typename U>
	struct rebind
	{
		using other = MpzAllocator<U>;
	};

	// ===================== 7. 分配器相等性判断（C++标准要求）=====================
	// 两个分配器相等：表示它们可以互相释放对方分配的内存（此处所有实例都指向同一个内存池，故恒等）
	template <typename U>
	bool operator==(const MpzAllocator<U>&) { return true; }

	template <typename U>
	bool operator!=(const MpzAllocator<U>&) { return false; }
};

