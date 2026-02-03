#pragma once
#include <chrono>

#include <windows.h>
#include <functional>

// ====================== 高精度计时工具 ======================
// 纳秒级计时，返回耗时（单位：微秒，μs）
double measure_time(std::function<void()> func, unsigned long long loop_count) {
	// 初始化高精度计数器
	LARGE_INTEGER freq;
	QueryPerformanceFrequency(&freq);
	LARGE_INTEGER start, end;

	// 预热：先跑一次，避免首次执行的缓存/分支预测干扰
	//func();

	// 开始计时
	QueryPerformanceCounter(&start);

	// 循环执行
	for (unsigned long long i = 0; i < loop_count; i++) { func(); }

	// 结束计时
	QueryPerformanceCounter(&end);

	// 计算耗时：(end-start) / 频率 * 1e6 → 转成微秒
	double elapsed = (end.QuadPart - start.QuadPart) * 1e6 / freq.QuadPart;
	return elapsed;
}