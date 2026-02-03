#include "Mpz.h"
#include "Utils.h"
#include <stdexcept>
#include <stack>
#include <random>
// 静态成员一定要在类外初始化
mpz_int::MpzOutputFormat mpz_int::OutputFormat = mpz_int::HexFormat;
mpz_int::MpzNegativeRule mpz_int::NegativeRule = mpz_int::GroundRule;
mpz_int::MpzThreadMode mpz_int::ThreadMode = mpz_int::MulThreadMode;
size_t mpz_int::ThreadThreshold = 4000;
const mpz_int mpz_int::MPZ_ONE(1);
const mpz_int mpz_int::MPZ_ZERO(0);
const mpz_int mpz_int::MPZ_INVALID;

mpz_int::mpz_int(const BigIntStr& bigIntStr, int positive, int base)
	: _Positive(positive)
{
	// 后续再去截取0x 0X - +这种多余的符号 先不考虑这些
	// 检查输入字符串合法性
	if (!CheckNumString(bigIntStr, base))
	{
		*this = MPZ_INVALID;
		return;
	}

	// 这里逻辑大端对齐方式比如11223344AABBCCDD 存储在vector<UINT32>中就是 {0x11223344,0xAABBCCDD}
	BigIntStr hexStr;
	// DecToHex_Str 包含了 清空前方无效'0' 以及压缩16进制的对齐
	if (base == 16) { hexStr = TrimZero_No_Replace(bigIntStr); }
	// 其余都是按10进制字符串 则转压缩16进制字符串
	else { hexStr = mpz_int::DecToHex_Str(bigIntStr); }

	// 一定要前补'0'凑齐8B倍数!!! 否则权重计算就是错的!!!
	//  zeroPad == 8 表示刚好8B倍数 无需填充
	size_t zeroPad = 8 - (hexStr.size() % 8);
	if (zeroPad != 8) { hexStr.insert(hexStr.begin(), zeroPad, '0'); }
	// 每8个字符串转1个UINT32 前一步刚好凑齐了8B倍数
	size_t blockSize = hexStr.size() / 8;
	_BigIntBlocks.reserve(blockSize);
	for (size_t i = 0; i < blockSize; i++)
	{
		UINT32 perBlock = std::stoul(hexStr.substr(8 * i, 8), nullptr, 16);
		_BigIntBlocks.push_back(perBlock);
	}
	//标记为有效数据
	_Valid = true;
}

mpz_int::mpz_int(const char* bigIntCStr, int positive, int base)
	: _Positive(positive)
{
	// 1. 编译期断言：禁止将空指针常量（nullptr/0）传入该构造函数
	static_assert(!std::is_same_v<std::remove_cv_t<decltype(bigIntCStr)>, std::nullptr_t>,
		"Null pointer (0/nullptr) cannot be passed to const char* constructor");

	// 2. 运行期检查：防止运行时传入空指针（比如变量赋值的nullptr）
	if (bigIntCStr == nullptr) {
		*this = MPZ_INVALID;
		return;
	}

	// 3. 复用原有逻辑（转std::string）
	*this = mpz_int(BigIntStr(bigIntCStr), positive, base);
}

mpz_int::mpz_int(const mpz_int& other)
{
	this->_Valid = other._Valid;
	this->_Positive = other._Positive;
	this->_BigIntBlocks = other._BigIntBlocks;
}

//移动构造
mpz_int::mpz_int(mpz_int&& other) noexcept
{
	this->_BigIntBlocks = std::move(other._BigIntBlocks);
	this->_Valid = other._Valid;
	this->_Positive = other._Positive;
	other = MPZ_INVALID;
}

//移动构造赋值
mpz_int& mpz_int::operator=(mpz_int&& other) noexcept
{
	this->_BigIntBlocks = std::move(other._BigIntBlocks);
	this->_Valid = other._Valid;
	this->_Positive = other._Positive;
	other = MPZ_INVALID;
	return *this;
}

mpz_int mpz_int::operator<<(UINT32 shift) const
{
	//左移 右补0 不影响真值结果
	if (!_Valid) { return MPZ_INVALID; }
	mpz_int m(*this);
	DoLeftShift_Unsigned_SIMD_Inplace(m._BigIntBlocks, shift);
	return m;
}

mpz_int mpz_int::operator>>(UINT32 shift) const
{
	if (!_Valid) { return MPZ_INVALID; }
	mpz_int m(*this);
	//右移 正数左补0 不需要修正真值
	DoRightShift_Unsigned_SIMD_Inplace(m._BigIntBlocks, shift);
	//右移 真值最大-1  不可能比-1还大 即绝对值不可能比1还小 如果是0 则修正为真值-1
	if (m._Positive < 0 && BigInt_EqualZero(m._BigIntBlocks)) { m._BigIntBlocks.front() = 1; }
	return m;
}

mpz_int& mpz_int::operator<<=(UINT32 shift)
{
	//左移 右补0 不影响真值结果
	if (!_Valid) { return *this; }
	DoLeftShift_Unsigned_SIMD_Inplace(_BigIntBlocks, shift);
	return *this;
}

mpz_int& mpz_int::operator>>=(UINT32 shift)
{
	if (!_Valid) { return *this; }
	//右移 正数左补0 不需要修正真值
	DoRightShift_Unsigned_SIMD_Inplace(_BigIntBlocks, shift);
	//右移 真值最大-1  不可能比-1还大 即绝对值不可能比1还小 如果是0 则修正为真值-1
	if (_Positive < 0 && BigInt_EqualZero(_BigIntBlocks)) { _BigIntBlocks.front() = 1; }
	return *this;
}

// 清理string 比 清空 vector快的多
BigIntStr mpz_int::TrimZero_No_Replace(const BigIntStr& bigIntStr, int base)
{
	BigIntStr res;
	// 找到开始有效位置索引
	size_t first_of_nozero = bigIntStr.find_first_not_of('0');
	// 全0字符串返回"0"，而不是空字符串""
	res = first_of_nozero == std::string::npos ? "0" : bigIntStr.substr(first_of_nozero);
	if (base == 16 && res.size() % 2 == 1) { res.insert(res.begin(), 1, '0'); }
	return res;
}

void mpz_int::TrimZero_Inplace(BigIntStr& bigIntStr, int base)
{
	// 找到开始有效位置索引
	size_t first_of_nozero = bigIntStr.find_first_not_of('0');
	// 全0字符串返回"0"，而不是空字符串""
	if (first_of_nozero == std::string::npos) { bigIntStr = "0"; }
	else { bigIntStr.erase(bigIntStr.cbegin(), bigIntStr.cbegin() + first_of_nozero); }
	//16进制压缩对齐
	if (base == 16 && bigIntStr.size() % 2 == 1) { bigIntStr.insert(bigIntStr.cbegin(), 1, '0'); }
}

// 清空 vector前置多余的无效0
BigIntBlocks mpz_int::TrimZero_No_Replace(const BigIntBlocks& bigInt)
{
	// 不改变原数据内容
	BigIntBlocks::const_iterator first_of_nozero = bigInt.cbegin();
	while (first_of_nozero != bigInt.cend() && *first_of_nozero == 0) { first_of_nozero++; }
	// 至少保留1位
	if (first_of_nozero == bigInt.cend()) { return { 0 }; }
	return BigIntBlocks(first_of_nozero, bigInt.cend());
}

//void mpz_int::SetMulThreadMode()
//{
//	mpz_int::ThreadMode = mpz_int::MulThreadMode;
//	std::cout << "Prepare the mpz multiply thread mode......" << std::endl;
//	MpzSumThreadGroup::GetInstance();
//}

BigIntStr mpz_int::DecToHex_Str(const BigIntStr& bigIntStr)
{
	// 不破坏原数据
	BigIntStr bigIntStrCopy = TrimZero_No_Replace(bigIntStr, 10);
	if (!CheckNumString(bigIntStrCopy, 10))
	{
		throw std::logic_error("Invalid input " + bigIntStr);
	}
	if (bigIntStrCopy == "0")
	{
		return "00";
	}
	BigIntStr hexRes;
	MpzStrDivRes divModRes = { bigIntStrCopy, "0" };
	// 除以16 不断获取商和余数  商继续迭代 余数存入结果集
	while (divModRes.quotient[0] != '0')
	{
		divModRes = QuickDiv_SmallScale_Base10(divModRes.quotient, 16);
		// 因为base是10 输出结果是10进制 假设输出余数14  要继续转化为E
		if (divModRes.remainder.size() > 1)
		{
			char highVal = divModRes.remainder[0] - '0';
			char lowVal = divModRes.remainder[1] - '0';
			hexRes.push_back(hex_asc_single_u(highVal * 10 + lowVal));
		}
		else
		{
			hexRes += divModRes.remainder;
		}
	}
	// 16进制压缩对齐
	if (hexRes.size() % 2 == 1)
	{
		hexRes.push_back('0');
	}
	// 原集逆转 得到正确的 16进制字符串结果集
	std::reverse(hexRes.begin(), hexRes.end());
	return hexRes;
}

BigIntStr mpz_int::HexToDec_Str(const BigIntStr& bigIntStr)
{
	// 不破坏原数据
	BigIntStr bigIntStrCopy = TrimZero_No_Replace(bigIntStr, 16);
	if (!CheckNumString(bigIntStrCopy, 16)) { throw std::logic_error("Invalid input " + bigIntStr); }
	if (bigIntStrCopy == "00") { return "0"; }
	BigIntStr decRes;
	MpzStrDivRes divModRes = { bigIntStrCopy, "00" };
	// 除以10 不断获取商和余数  商继续迭代 余数存入结果集
	while (divModRes.quotient != "00")
	{
		divModRes = QuickDiv_SmallScale_Base16(divModRes.quotient, 10);
		// 虽然base是16 但是模10 余数一定是'0'-'9' 但是QuickDiv_SmallScale_Base16 会自动对齐为01 02 03 这样的
		// 保险起见 防止越界 加个size判断 实际一定是去除前面的'0'
		if (divModRes.remainder.size() > 1) { decRes += divModRes.remainder[1]; }
		else { decRes += divModRes.remainder[0]; }
	}
	// 10进制不需要压缩对齐
	// 原集逆转 得到正确的 10进制字符串结果集
	std::reverse(decRes.begin(), decRes.end());
	return decRes;
}

mpz_int mpz_int::SimpleAdd(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	//符号位相同
	if (mpz1._Positive == mpz2._Positive)
	{
		//做绝对值运算 返回相同符号位
		return mpz_int(DoSimpleAdd_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks), mpz1._Positive);
	}
	//符号位不相同
	//比较绝对值
	int absCmpRes = DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	if (absCmpRes == 0) return MPZ_ZERO;
	//如果考虑到符号位 则一定要对齐 否则补码运算就是错的!!!!!!
	mpz_int M1(mpz1), M2(mpz2);
	MpzAlign_Inplace(M1, M2);

	//原地补码
	//补码准备，正数不变 负数取补码
	BigIntBlocks M1ComBlocks = M1._BigIntBlocks;
	BigIntBlocks M2ComBlocks = M2._BigIntBlocks;
	//BigIntBlocks finalBlockRes;
	int finalPositive = 0;
	//原地补码
	if (M1._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	if (M2._Positive < 0) { DoQuickTwo_Complement_Inplace(M2ComBlocks); }

	//做原地补码加法
	DoSimpleAdd_Unsigned_Inplace(M1ComBlocks, M2ComBlocks);
	//符号位取决于绝对值大的一方
	if (absCmpRes > 0) {
		finalPositive = M1._Positive;
		//M1绝对值大，且M1为负 则一定溢出 真值修正
		if (M1._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	}
	else
	{
		finalPositive = M2._Positive;
		//M2绝对值大，且M2为负 则一定溢出 真值修正
		if (M2._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	}
	//截断溢出高位
	if (M1ComBlocks.size() > M1._BigIntBlocks.size()) { M1ComBlocks.erase(M1ComBlocks.begin(), M1ComBlocks.begin() + 1); }
	return mpz_int(M1ComBlocks, finalPositive);
}

void mpz_int::SimpleAdd_Inplace(mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { mpz1 = MPZ_INVALID; }
	//符号位相同
	if (mpz1._Positive == mpz2._Positive)
	{
		//原地做绝对值运算 本身符号位不变
		DoSimpleAdd_Unsigned_Inplace(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
		return;
	}
	//符号位不相同
	//如果考虑到符号位 则一定要对齐 否则补码运算就是错的!!!!!!
	//比较绝对值
	int absCmpRes = DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	if (absCmpRes == 0)
	{
		mpz1 = MPZ_ZERO;
		return;
	}
	//原地补码 需要对齐
	//补码准备，正数不变 负数取补码
	BigIntBlocks& M1ComBlocks = mpz1._BigIntBlocks;
	BigIntBlocks M2ComBlocks = mpz2._BigIntBlocks;
	//原地对齐
	BigIntAlign_Inplace(M1ComBlocks, M2ComBlocks);
	//原地补码
	if (mpz1._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	if (mpz2._Positive < 0) { DoQuickTwo_Complement_Inplace(M2ComBlocks); }

	//做原地补码加法
	DoSimpleAdd_Unsigned_Inplace(M1ComBlocks, M2ComBlocks);
	//符号位取决于绝对值大的一方
	if (absCmpRes > 0) {
		//M1绝对值大，且M1为负 则一定溢出 真值修正
		if (mpz1._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	}
	else
	{
		mpz1._Positive = mpz2._Positive;
		//M2绝对值大，且M2为负 则一定溢出 真值修正
		if (mpz2._Positive < 0) { DoQuickTwo_Complement_Inplace(M1ComBlocks); }
	}
	//截断溢出高位
	if (M1ComBlocks.size() > mpz1._BigIntBlocks.size()) { M1ComBlocks.erase(M1ComBlocks.begin(), M1ComBlocks.begin() + 1); }

}

BigIntBlocks mpz_int::DoSimpleAdd_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//其中一个为0 返回另1个
	if (BigInt_EqualZero(B1)) { return B2; }
	if (BigInt_EqualZero(B2)) { return B1; }
	// 参数准备
	BigIntBlocks addRes;
	// 非原地加法可以不用对齐长度
	// 逆向遍历索引
	size_t b1Idx = B1.size() - 1;
	size_t b2Idx = B2.size() - 1;
	addRes.resize(std::max(B1.size(), B2.size()) + 1, 0);
	size_t retIdx = addRes.size() - 1;
	UINT32 carry = 0;
	UINT64 d1 = 0, d2 = 0;
	UINT64 tempSum = 0;
	//逐位遍历加
	while (b1Idx != SIZE_MAX || b2Idx != SIZE_MAX || carry)
	{
		d1 = b1Idx != SIZE_MAX ? B1[b1Idx--] : 0;
		d2 = b2Idx != SIZE_MAX ? B2[b2Idx--] : 0;
		tempSum = d1 + d2 + carry;
		// 看第33位的值 即为进位标志
		carry = static_cast<UINT32>(tempSum >> 32);
		// 直接截断UINT64的低32位
		addRes[retIdx--] = static_cast<UINT32>(tempSum);
	}
	// 清空进位0 或者结果就是很多个0  为了适配后面的a-b , a+(-b),(-a)+b
	TrimZero_Inplace(addRes);
	return addRes;
}

void mpz_int::DoSimpleAdd_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//其中一个为0 直接返回另1个
	if (BigInt_EqualZero(B2)) { return; }
	if (BigInt_EqualZero(B1))
	{
		B1 = B2;
		return;
	}
	// 参数准备
	// 原地加法需要对齐 必须满足B1Size >= B2Size
	if (B1.size() < B2.size())
	{
		B1.reserve(B2.size() + 1);
		B1.insert(B1.begin(), B2.size() - B1.size(), 0);
	}
	// 逆向遍历索引
	size_t b1Idx = B1.size() - 1;
	size_t b2Idx = B2.size() - 1;
	UINT32 carry = 0;
	UINT64 d1 = 0, d2 = 0;
	UINT64 tempSum = 0;
	//逐位遍历加
	while (b1Idx != SIZE_MAX || b2Idx != SIZE_MAX)
	{
		d1 = b1Idx != SIZE_MAX ? B1[b1Idx] : 0;
		d2 = b2Idx != SIZE_MAX ? B2[b2Idx--] : 0;
		tempSum = d1 + d2 + carry;
		// 看第33位的值 即为进位标志
		carry = static_cast<UINT32>(tempSum >> 32);
		// 直接截断UINT64的低32位
		B1[b1Idx--] = static_cast<UINT32>(tempSum);
	}
	//如果还剩多余进位 进位插在B1最前方
	if (carry) { B1.insert(B1.begin(), carry); }
	// 清空前方多余无效0 至少保留1个0不会为空
	TrimZero_Inplace(B1);
}

mpz_int mpz_int::SimpleSum(const std::vector<mpz_int>& mpzs)
{
	if (mpzs.empty()) { return MPZ_ZERO; }
	size_t mpzsSize = mpzs.size();
	mpz_int mpzSumRes(mpzs.front());
	for (size_t i = 1; i < mpzsSize; i++)
	{
		if (!mpzs[i]._Valid) { return MPZ_INVALID; }
		else { SimpleAdd_Inplace(mpzSumRes, mpzs[i]); };
	}
	return mpzSumRes;
}

BigIntBlocks mpz_int::DoSimpleSum_Unsigned(const std::vector<BigIntBlocks>& Bs)
{
	if (Bs.empty()) { return { 0 }; }
	size_t BsSize = Bs.size();
	BigIntBlocks sumRes{ Bs.front() };
	for (size_t i = 1; i < BsSize; i++) { DoSimpleAdd_Unsigned_Inplace(sumRes, Bs[i]); }
	return sumRes;
}

//BigIntBlocks mpz_int::DoQuicknessSum_Unsigned_MulThread(const std::vector<BigIntBlocks>& Bs)
//{
//	//1.统计求和总数量
//	size_t totalSumNum = Bs.size();
//	if (totalSumNum == 0) { return { 0 }; }
//	if (totalSumNum == 1) { return Bs.front(); }
//
//	//2.获取当前cpu核心数据量 利用一半核心般效率较高
//	size_t threadNum = std::thread::hardware_concurrency() / 2;
//	//最少1核(防止出错)
//	if (threadNum == 0) { threadNum = 1; }
//	//块数量小于cpu核心*2 比如12核cpu 需求和数量至少为24 才能体现多线程的效率
//	if (totalSumNum < threadNum * 2) { return DoSimpleSum_Unsigned(Bs); }
//
//	//3.拆分子任务
//	size_t taskNum_NormalThread = totalSumNum / threadNum;	//普通线程分配的任务数量
//	size_t taskNumRemains = totalSumNum % threadNum;		//余数 
//	size_t taskNum_CoreThread = taskNum_NormalThread + 1;	//核心线程多分配1个任务数量
//	size_t perStart = 0, perEnd = 0;						//任务区间[start,end) 每个核心需要处理的任务区间
//	std::vector<BigIntBlocks> sumRes_PerThread(threadNum);  //子线程的计算结果数量
//	//std::vector<std::thread> threads;						//所有的线程
//	MpzSumThreadGroup& threadGp = MpzSumThreadGroup::GetInstance();
//	//threads.reserve(threadNum);
//	//将多任务分配给前面的核心线程
//	//lambda表达式优势
//	//无需再写一个全局函数，参数简单可以直接在[&]引用，减少判断即出错情况，代码简洁仅在内部调用不对外提供
//	auto Add_MulThread_Wrap = [&](size_t start, size_t end, size_t threadIdx) ->void
//		{
//			size_t bSize = end - start;
//			if (bSize == 0) { sumRes_PerThread[threadIdx] = { 0 }; }
//			else if (bSize == 1) { sumRes_PerThread[threadIdx] = (Bs[start]); }
//			else
//			{
//				BigIntBlocks perSum{ Bs[start] };
//				for (size_t i = start + 1; i < end; i++)
//				{
//					DoSimpleAdd_Unsigned_Inplace(perSum, Bs[i]);
//				}
//				//移动拷贝
//				sumRes_PerThread[threadIdx] = std::move(perSum);
//			}
//		};
//
//	for (size_t i = 0; i < taskNumRemains; i++)
//	{
//		perStart = perEnd;
//		perEnd = perStart + taskNum_CoreThread;
//		//创建子线程
//		// 捕获所需值，避免循环变量覆盖
//		threadGp.SubmitTask(i, [&Add_MulThread_Wrap, &Bs, &sumRes_PerThread, perStart, perEnd, i]()
//			{
//				Add_MulThread_Wrap(perStart, perEnd, i);
//			});
//	}
//	//将正常任务分配给后面的线程
//	for (size_t i = taskNumRemains; i < threadNum; i++)
//	{
//		perStart = perEnd;
//		perEnd = perStart + taskNum_NormalThread;
//		//创建子线程
//		// 捕获所需值，避免循环变量覆盖
//		threadGp.SubmitTask(i, [&Add_MulThread_Wrap, &Bs, &sumRes_PerThread, perStart, perEnd, i]()
//			{
//				Add_MulThread_Wrap(perStart, perEnd, i);
//			});
//	}
//	threadGp.WaitAllDone();
//	//最后做一次单线程简单加法
//	return DoSimpleSum_Unsigned(sumRes_PerThread);
//}

mpz_int mpz_int::SimpleSub_Mendcode(const mpz_int& mpz1, const mpz_int& mpz2)
{
	mpz_int mpz2Reverse(mpz2);
	mpz2Reverse._Positive *= -1;
	return SimpleAdd(mpz1, mpz2Reverse);
}

BigIntBlocks mpz_int::DoSimpleSub_Unsigned_Mendcode(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	// 做减法一定要符号扩展对齐 成相同长度的 不然补位加法会丢失数据
	BigIntBlocks BB1(B1), BB2(B2);
	//原地对齐
	BigIntAlign_Inplace(BB1, BB2);
	//原地补码
	DoQuickTwo_Complement_Inplace(BB2);
	//原地加法
	DoSimpleAdd_Unsigned_Inplace(BB1, BB2);
	// 减法转化为补位加法 多出的高位要舍去 有进位必定只会多出1位 舍去高位
	if (BB1.size() > B1.size()) { BB1.erase(BB1.begin(), BB1.begin() + 1); }
	//这里还需要清理前方无效0 比如0x1010 - 0x1010 结果是0x00 补码加法的结果可能是0x000000
	TrimZero_Inplace(BB1);
	return BB1;
}

void mpz_int::SimpleSub_Mendcode_Inplace(mpz_int& mpz1, const mpz_int& mpz2)
{
	mpz_int mpz2Reverse(mpz2);
	mpz2Reverse._Positive *= -1;
	SimpleAdd_Inplace(mpz1, mpz2Reverse);
}

void mpz_int::DoSimpleSub_Unsigned_Mendcode_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//记录原始的B1大小
	size_t originB1Size = B1.size();
	// 做减法一定要符号扩展对齐 成相同长度的 不然补位加法会丢失数据
	BigIntBlocks BB2(B2);
	//原地对齐
	BigIntAlign_Inplace(B1, BB2);
	//原地补码
	DoQuickTwo_Complement_Inplace(BB2);
	//原地加法
	DoSimpleAdd_Unsigned_Inplace(B1, BB2);
	// 减法转化为补位加法 多出的高位要舍去 有进位必定只会多出1位 舍去高位
	if (B1.size() > originB1Size) { B1.erase(B1.begin(), B1.begin() + 1); }
	//这里还需要清理前方无效0 比如0x1010 - 0x1010 结果是0x00 补码加法的结果可能是0x000000
	TrimZero_Inplace(B1);
}

void mpz_int::DoSimpleSub_Unsigned_Borrow_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	int cmpRes = DoCompare_Unsigned(B1, B2);
	if (cmpRes == 0)
	{
		B1 = { 0 };
		return;
	}
	size_t maxSize = std::max(B1.size(), B2.size());
	//借位模拟无符号数减法 先对齐，后前方填充1
	if (cmpRes < 0)
	{
		B1.reserve(B2.size() + 1);
		B1.insert(B1.begin(), B2.size() - B1.size(), 0);
		B1.insert(B1.begin(), 1, 1);
	}
	//这里一定保证了B1 > B2
	//这里如果用INT64可能会出现问题，因为INT64没法表示所有的UINT64(但是绝大多数情况下块数不可能超出INT64_MAX)
	//为什么可以用 b1Idx != UINT64_MAX 而不是b1Idx>=0?
	//因为size-1最大是 UINT64_MAX-1 而UINT64_MAX刚好可以哪来判断循环终止
	//不能用b1Idx>=0 因为无符号数始终>=0 死循环
	size_t b1Idx = B1.size() - 1, b2Idx = B2.size() - 1;
	size_t borrowIdx = 0;
	while (b1Idx != SIZE_MAX && b2Idx != SIZE_MAX)
	{
		auto& perB1 = B1[b1Idx];
		const auto& perB2 = B2[b2Idx];
		//够减直接减
		if (perB1 >= perB2) { perB1 -= perB2; }
		//不够减借位
		else
		{
			borrowIdx = b1Idx - 1;
			//一定是可以找到借位数据的 borrowIdx != SIZE_MAX都可以不用写
			while (borrowIdx != SIZE_MAX && B1[borrowIdx] == 0)
			{
				//不够借位的都滞0xFFFFFFFF 即UINT32_MAX
				B1[borrowIdx] = UINT32_MAX;
				borrowIdx--;
			}
			if (borrowIdx == SIZE_MAX) { throw std::runtime_error("DoSimpleSub_Unsigned_Borrow_Inplace borrow exception!"); }
			B1[borrowIdx] -= 1;
			perB1 = (UINT32_MAX - perB2) + perB1 + 1;
		}
		b1Idx--, b2Idx--;
	}
	//去除借位
	if (B1.size() > maxSize) { B1.erase(B1.begin(), B1.begin() + 1); }

	//去除前导多余0
	TrimZero_Inplace(B1);
}

mpz_int mpz_int::SimpleMul(const mpz_int& mpz1, const mpz_int& mpz2)
{
	//其中一个无效 直接返回无效数据
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	//作无符号数乘法
	mpz_int mpzMulRes(DoSimpleMul_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks));
	//0 默认符号位1正
	if (mpzMulRes.equalZero()) { mpzMulRes._Positive = 1; }
	//跟新最终的符号位
	else { mpzMulRes._Positive = mpz1._Positive * mpz2._Positive; }
	return mpzMulRes;
}

BigIntBlocks mpz_int::DoSimpleMul_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//朴素乘法 优势：不需要对齐，没有递归开销，可以提前预留结果集大小，最后做一次全加法（可以利用硬件多线程加速 多线程加法）
	// 在1MB单位数据以下 效率直接完爆 递归分治乘法
	//其中1个为0 直接返回0
	if (BigInt_EqualZero(B1) || BigInt_EqualZero(B2)) { return { 0 }; }
	// 可优化点 乘法满足交换律
	// 故以少位数块作为外循环即乘数，高位数块作为内循环即被乘数 可以适当减少内存开销以及 减少最终的加法次数
	//高位在前，低位在后 故从后往前遍历 !!!单独考虑下相等的情况 ===>确保不会出现 outerBlocks和innerBlocks指向同一个块
	//满足outerBlocks <= innerBlocks
	bool smallerCmpRes = B1.size() < B2.size();
	//外循环===>乘数块
	const BigIntBlocks& outerBlocks = smallerCmpRes ? B1 : B2;
	//内循环被乘数块===>被乘数块
	const BigIntBlocks& innerBlocks = smallerCmpRes ? B2 : B1;
	//需要存放的参与加法中间大整数数量    ===> 乘数块数外循环次数
	std::vector<BigIntBlocks> allBlocksRes;
	allBlocksRes.reserve(outerBlocks.size());
	//做每一次子块乘法需要在末尾填充的0数量 即权重
	size_t mulCount = 0;
	size_t outerTotalSize = outerBlocks.size(), innerTotalSize = innerBlocks.size();
	UINT32 perOuterVal = 0, perInnerVal = 0;
	UINT64 perMul = 0;
	//乘数遍历 逆向索引遍历 配合const& 避免多余的深拷贝
	for (size_t outerIdx = outerBlocks.size() - 1; outerIdx != SIZE_MAX; outerIdx--)
	{
		perOuterVal = outerBlocks[outerIdx];
		//如果乘数为0 可以假装跳过一次乘法(实际必须做了一次乘法输出0)
		if (perOuterVal == 0)
		{
			mulCount++;
			continue;
		}
		//预留大小<=被乘数块+1+mulCount ===>内循环次数+1+mulCount
		UINT32 carry = 0;
		BigIntBlocks perBlocksRes;
		perBlocksRes.reserve(innerTotalSize + 1 + mulCount);
		//索引对齐内循环 及被乘数 最后再去补首部的进位 尾部的权重 
		perBlocksRes.resize(innerTotalSize, 0);
		for (size_t innerSize = innerTotalSize - 1; innerSize != SIZE_MAX; innerSize--)
		{
			perInnerVal = innerBlocks[innerSize];
			//当前子块乘积结果 一定不会溢出UINT64范围
			perMul = static_cast<UINT64>(perInnerVal) * static_cast<UINT64>(perOuterVal) + carry;
			//跟新carry 高32位即进位数值
			carry = static_cast<UINT32>(perMul >> 32);
			//添加进结果集 截断低32位即当前数值
			//不是push_back 应该是头插 或者说对齐被乘数的索引
			perBlocksRes[innerSize] = static_cast<UINT32>(perMul);
		}
		//!!!还需要考虑最后一次的进位!!! 容易忽略而且是首部插入
		if (carry != 0) { perBlocksRes.insert(perBlocksRes.begin(), 1, carry); }
		//!!!左移mulCount 即尾部补权重0 插入mulCount个0
		perBlocksRes.insert(perBlocksRes.end(), mulCount, 0);
		mulCount++;
		//添加到最终求和集中 移动拷贝几乎零成本 尤其针对局部临时变量
		allBlocksRes.push_back(std::move(perBlocksRes));
	}
	//仅做一次完整的求和 可以硬件加速
	//加法已经帮我们做了保留有效数据
	////舍去前面无效的0
	//TrimZero_Replace(finalMulRes);
	//返回最终朴素乘法结果集
	//当UINT32块数量规模大于4000B(当然也要看硬件) 多线程才逐渐有优势 多线程加法
	//return DoSimpleSum_Unsigned(allBlocksRes);
	//if (allBlocksRes.size() * 4 > ThreadThreshold && ThreadMode == MulThreadMode)
	//{
	//	std::cout << "开启多线程" << std::endl;
	//	return DoQuicknessSum_Unsigned_MulThread(allBlocksRes);
	//}
	//当UINT32块数量规模小于1000 多线程的开销反而大
	//else { return  DoSimpleSum_Unsigned(allBlocksRes); }

	return  DoSimpleSum_Unsigned(allBlocksRes);
}

// 快乘 通用版本
mpz_int mpz_int::QuickMul(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	//不改变原数据
	// 这边一定保证了 M1,M2的块至少长度1块
	mpz_int mpzMulRes(DoQuickMul_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks));
	// 跟新符号位 0固定+
	if (mpzMulRes.equalZero()) { mpzMulRes._Positive = 1; }
	// 非0则两个符号位相乘
	else { mpzMulRes._Positive = mpz1._Positive * mpz2._Positive; }
	return mpzMulRes;
}

// 快乘 卡拉次巴算法 递归版本
BigIntBlocks mpz_int::DoQuickMul_Unsigned_Recursion(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//其中1个为0 直接返回0 不需要对齐就可以判断 减少乘法递归次数 可以提升非常高的效率 因为大部分情况初始数据都是不对齐的
	if (BigInt_EqualZero(B1) || BigInt_EqualZero(B2)) { return { 0 }; }
	// 为了保证程序不出错 最好还是对齐 牺牲一点效率
	BigIntBlocks BB1(B1);
	BigIntBlocks BB2(B2);
	BigIntAlign_Inplace(BB1, BB2);

	size_t bSize = BB1.size();
	if (bSize == 1) { return splitUINT64ToBigIntBlocks(static_cast<UINT64>(BB1.front()) * static_cast<UINT64>(BB2.front())); }

	//权重计算
	size_t halfSize = bSize / 2;
	size_t leftWeight = bSize - halfSize;
	BigIntBlocks a(BB1.begin(), BB1.begin() + halfSize);
	BigIntBlocks b(BB1.begin() + halfSize, BB1.end());
	BigIntBlocks c(BB2.begin(), BB2.begin() + halfSize);
	BigIntBlocks d(BB2.begin() + halfSize, BB2.end());

	// 四次递归方法 小于8*32 = 256bit 时 采用4次递归 乘法与加减法差距不明显 代码更优雅
	// KARATSUBA_THRESHOLD 256b
	if (bSize < 128)
	{
		BigIntBlocks ac = DoQuickMul_Unsigned_Recursion(a, c);
		BigIntBlocks bc = DoQuickMul_Unsigned_Recursion(b, c);
		BigIntBlocks ad = DoQuickMul_Unsigned_Recursion(a, d);
		BigIntBlocks bd = DoQuickMul_Unsigned_Recursion(b, d);
		// 乘以权重
		ac.insert(ac.end(), leftWeight * 2, 0);
		bc.insert(bc.end(), leftWeight, 0);
		ad.insert(ad.end(), leftWeight, 0);
		//相加 加法不需要对齐
		return DoSimpleSum_Unsigned({ ac, bc, ad, bd });
	}
	else
	{
		// 优化到三次递归
		// 从4次递归 减少到3次 原来的ad+bc = (a+b)(c+d)-ac-bd 所以只需要递归计算ac,bd ,(a+b)(c+d) 递归一次乘法的开销远大于加减法
		BigIntBlocks ac = DoQuickMul_Unsigned_Recursion(a, c);
		BigIntBlocks bd = DoQuickMul_Unsigned_Recursion(b, d);
		//(a+b)(c+d)
		BigIntBlocks a_plus_b = DoSimpleAdd_Unsigned(a, b), c_plus_d = DoSimpleAdd_Unsigned(c, d);
		// 必须要对齐!!!
		BigIntAlign_Inplace(a_plus_b, c_plus_d);
		BigIntBlocks a_plus_b_mul_c_plus_d = DoQuickMul_Unsigned_Recursion(a_plus_b, c_plus_d);
		// ac+bd
		BigIntBlocks ac_plus_bd = DoSimpleAdd_Unsigned(ac, bd);
		BigIntBlocks midRes = DoSimpleSub_Unsigned_Mendcode(a_plus_b_mul_c_plus_d, ac_plus_bd);
		// 乘以权重
		ac.insert(ac.end(), leftWeight * 2, 0);
		midRes.insert(midRes.end(), leftWeight, 0);
		// 相加 加法不需要对齐
		return DoSimpleSum_Unsigned({ ac, midRes, bd });
	}
}

// 快乘 卡拉次巴算法 递归转迭代版本
BigIntBlocks mpz_int::DoQuickMul_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	//其中1个为0 直接返回0 不需要对齐就可以判断 减少乘法递归次数 可以提升非常高的效率 因为大部分情况初始数据都是不对齐的
	if (BigInt_EqualZero(B1) || BigInt_EqualZero(B2)) { return { 0 }; }
	if (B1.size() == 1 && B1.front() == 1U) { return B2; }
	if (B2.size() == 1 && B2.front() == 1U) { return B1; }

	// 拷贝 对齐 不改变原数据
	BigIntBlocks BB1(B1);
	BigIntBlocks BB2(B2);
	BigIntAlign_Inplace(BB1, BB2);

	//对齐长度为1 直接手动计算
	if (BB1.size() == 1) { return splitUINT64ToBigIntBlocks(static_cast<UINT64>(BB1.front()) * static_cast<UINT64>(BB2.front())); }
	//分治任务栈 入栈顺序C,B,A
	std::stack<MulPair> mulTaskStack;
	//子任务结果栈 入栈顺序A,B,C 出栈顺序C,B,A
	std::stack<BigIntBlocks> mulResStack;
	//过程子任务权重
	size_t mulScale = 0;
	//过程输入数据长度
	size_t mulSize = 0;
	//过程半权重
	size_t halfSize = 0;
	//子任务
	BigIntBlocks tA, tB, tC;
	//分治乘法xh,xl,yh,yl部分
	BigIntBlocks xh, xl, yh, yl;
	//根乘法对 入栈
	mulTaskStack.push(MulPair(BB1, BB2, 0));

	//遍历栈进行分治
	while (!mulTaskStack.empty())
	{
		MulPair& mulPairTop = mulTaskStack.top();

		//Status == 1 表示已经分治过 需要合并子任务
		if (mulPairTop.Status == 1)
		{
			//依次从结果集 出栈C,B,A
			tC = mulResStack.top(); mulResStack.pop();
			tB = mulResStack.top(); mulResStack.pop();
			tA = mulResStack.top(); mulResStack.pop();
			//求合并乘法 权重 向上取整
			mulScale = mulPairTop.X.size() - mulPairTop.X.size() / 2;
			//原地借位减法  tC - tB - tA
			DoSimpleSub_Unsigned_Borrow_Inplace(tC, tB);
			DoSimpleSub_Unsigned_Borrow_Inplace(tC, tA);
			//乘以权重
			tA.insert(tA.end(), mulScale * 2, 0);
			tC.insert(tC.end(), mulScale, 0);
			//原地加法 uA * base^(scale * 2) + (uC - uA - uB)  base^scale + uB 
			DoSimpleAdd_Unsigned_Inplace(tA, tC);
			DoSimpleAdd_Unsigned_Inplace(tA, tB);
			//一次子任务 完成
			//入结果栈 
			mulResStack.push(std::move(tA));
			//弹出栈分治栈 
			mulTaskStack.pop();
			continue;
		}
		mulSize = mulPairTop.X.size();
		//长度为0 直接计算结果0
		if (mulSize == 0)
		{
			//入结果栈
			mulResStack.push({ 0 });
			//弹出栈分治栈
			mulTaskStack.pop();
		}
		//长度为1 直接计算结果 UINT32 * UINT32
		else if (mulSize == 1)
		{
			//入结果栈
			mulResStack.push(splitUINT64ToBigIntBlocks(static_cast<UINT64>(mulPairTop.X.front() * static_cast<UINT64>(mulPairTop.Y.front()))));
			//弹出栈分治栈
			mulTaskStack.pop();
		}
		//长度大于1 继续分治
		else
		{
			//标记 需要分治 且进行分治
			mulPairTop.Status = 1;
			halfSize = mulSize / 2;
			//子乘法各个部分
			xh = BigIntBlocks(mulPairTop.X.begin(), mulPairTop.X.begin() + halfSize);
			xl = BigIntBlocks(mulPairTop.X.begin() + halfSize, mulPairTop.X.end());
			yh = BigIntBlocks(mulPairTop.Y.begin(), mulPairTop.Y.begin() + halfSize);
			yl = BigIntBlocks(mulPairTop.Y.begin() + halfSize, mulPairTop.Y.end());
			BigIntBlocks ch = DoSimpleAdd_Unsigned(xh, xl);
			BigIntBlocks cl = DoSimpleAdd_Unsigned(yh, yl);
			//C部分一定要对齐
			BigIntAlign_Inplace(ch, cl);
			//依次拆分为C,B,A入栈
			mulTaskStack.push(MulPair(std::move(ch), std::move(cl), 0));	//C
			mulTaskStack.push(MulPair(std::move(xl), std::move(yl), 0));	//B
			mulTaskStack.push(MulPair(std::move(xh), std::move(yh), 0));	//A
		}
	}
	//弹出最终的结果集 返回的是深拷贝 
	return  mulResStack.top();
}

mpz_int mpz_int::SimpleDivOnly(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	if (mpz_int::NegativeRule == mpz_int::ToZeroRule) { return  SimpleDivOnly_Cpp(mpz1, mpz2); }
	else { return SimpleDivOnly_Py(mpz1, mpz2); }
}

// 商结果向下取整 地板除法
mpz_int mpz_int::SimpleDivOnly_Py(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	//除法规则	(无符号数中有判断除数不能为0的逻辑 不用再重复判断)
	// 将输入做绝对值整除,符号位相乘，若结果为负数需要再次修正 即将商-1 
	//将输入做绝对值整除 获得商和余数
	const BigIntDivMod& divModRes = DoSimpleDivMod_Unsigned_Bin_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	const BigIntBlocks& quotientRes = divModRes.first;
	// 商0 直接返回0
	if (BigInt_EqualZero(quotientRes)) { return MPZ_ZERO; }
	// 输入两侧符号不相同相同 最终为负数 需要修正结果 
	if (mpz1._Positive != mpz2._Positive) { return mpz_int(DoSimpleAdd_Unsigned(quotientRes, { 1 }), -1); }
	//输入两侧符号相同 最终为正数 不需要考虑修正商
	else { return mpz_int(quotientRes); }
}

// 商结果 向0靠齐 靠零除法
mpz_int mpz_int::SimpleDivOnly_Cpp(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }

	bool cmpRes = mpz1._BigIntBlocks.size() == mpz2._BigIntBlocks.size();
	const BigIntDivMod& divModRes = cmpRes ? DoSimpleDivMod_Unsigned_Dec_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks) : DoSimpleDivMod_Unsigned_Bin_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	const BigIntBlocks& quotientRes = divModRes.first;
	//2.商为0 直接输出0
	if (BigInt_EqualZero(quotientRes)) { return MPZ_ONE; }
	//3.直接返回绝对值的结果 并且带上符号 无需修正
	return mpz_int(quotientRes, mpz1._Positive * mpz2._Positive);
}

// 二分法 求商模
BigIntDivMod mpz_int::DoSimpleDivMod_Unsigned_BinaryMethod(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	// 除数不能为0
	if (BigInt_EqualZero(B2)) { throw std::logic_error("Invalid divisor 0!"); }
	// 被除数为0 除数不为0 结果直接为0
	if (BigInt_EqualZero(B1)) { return BigIntDivMod({ 0 }, { 0 }); }
	// 被除数为任意 除数为1 ===> 商被除数 模0
	if (DoCompare_Unsigned(B2, { 1 }) == 0) { return BigIntDivMod(B1, { 0 }); }
	//比较被除数和除数(这里都是无符号数)
	int inputCmpRes = DoCompare_Unsigned(B1, B2);
	// 相等 ===> 商1 模0
	if (inputCmpRes == 0) { return BigIntDivMod({ 1 }, { 0 }); }
	// 被除数 小于 除数 ===>商0 模被除数
	if (inputCmpRes < 0) { return BigIntDivMod({ 0 }, B1); }
	// 被除数大整数 除数4B的小整数 直接模拟手动除法 不用其它算法
	if (B2.size() == 1)
	{
		// 构造商余结果集
		BigIntDivMod divModRes({}, {});
		// 商结果
		BigIntBlocks& bigIntQuotientRes = divModRes.first;
		// 余数结果
		BigIntBlocks& remainderRes = divModRes.second;
		UINT64 divisor = B2[0];
		UINT64 remainderProc = 0, quotientProc = 0;
		UINT64 valProc = 0;
		for (const UINT32 perVal : B1)
		{
			// procVal = 上一层的余数*权重(2^32) + 当前数值
			valProc = perVal + (remainderProc << 32);
			// 跟新商
			quotientProc = valProc / divisor;
			// 跟新余数
			remainderProc = valProc % divisor;
			// 第一个有效数之前的0都是无效 不添加 是商!!! 不是余数 之前写的remainderProc == 0错了
			if (bigIntQuotientRes.empty() && quotientProc == 0) { continue; }
			// valProc可能会超出UINT32_MAX 但是单个商块quotient一定不会超出UINT32_MAX
			bigIntQuotientRes.push_back(static_cast<UINT32>(quotientProc));
		}
		// 处理商全0的情况
		if (bigIntQuotientRes.empty()) { bigIntQuotientRes.push_back(0); }
		// 与UINT32求模 结果必定 < UINT32_MAX 不会溢出
		remainderRes.push_back(static_cast<UINT32> (remainderProc));
		return divModRes;
	}

	// 两侧都是大整数
	//尝试用二分法的思想 试商 自己暂时这么想的(后续应该可以用别的办法 并且 混合二分法)
	//此方法可行在 其实不会做太多的乘法(平均情况) 移位,加法，减法效率都很高
	else
	{
		//块相同 商为1 余数即被除数 减去 除数（前面保证了B1>B2）
		size_t diffBlockSize = B1.size() - B2.size();
		//这里是错误的 比如22/11 块相同 但是商不是1!!!!!
		/*if (diffBlockSize == 0) return BigIntDivModRes({ 1 }, DoSimpleSub_Unsigned(B1, B2));*/

		// 被除数 大于 除数 二分试商法
		//最初未优化版本 低 高 这里一定是从 [1,被除数-1] 不想再多算一次除数-1 故选取[1,被除数]
		//这里已经可以确定被除数大于除数，在此基础上，设被除数X块，除数Y块，则商的上限块数High必定是(X-Y)+1,下限块数Low必定是(X-Y-1) 且都是从被除数中取
		//这个边界一定要处理好!!! 这是算法效率优化的核心 也是最容易出问题的地方
		BigIntBlocks Low = diffBlockSize > 1 ? GetHighBlocks(B1, diffBlockSize - 1) : BigIntBlocks(1);
		BigIntBlocks High = GetHighBlocks(B1, diffBlockSize + 1);
		BigIntBlocks Mid(0);
		BigIntBlocks tryMulRes(0);
		int tryCmpRes = 1;
		//标记位 记录最后一次处理情况 可减少一次求余数的乘法
		bool lastMulHigh = false;
		//初始状态被除数B1 必定 > 1（前面已经判断过了）
		//当Low<=High 循环一直进行
		int binaryCount = 0;
		do
		{
			//右移1位 等价于除2 且自动向下取整
			Mid = DoRightShift_Unsigned(DoSimpleAdd_Unsigned(Low, High), 1);
			//则进行全乘法
			tryMulRes = DoSimpleMul_Unsigned(Mid, B2);
			//比较 tryMulRes 与 被除数 
			tryCmpRes = DoCompare_Unsigned(tryMulRes, B1);
			//如果不相等 直接进行下面的判断 无需进行全乘法
			//mulRes < 被除数 偏小，需要跟新Low = Mid + 1 ,High不变
			if (tryCmpRes < 0)
			{
				Low = DoSimpleAdd_Unsigned(Mid, { 1 });
				lastMulHigh = true; //跟新的是Low,则参与乘法的是High
			}
			//mulRes > 被除数 偏大，需要跟新High = Mid - 1 ,Low不变
			else if (tryCmpRes > 0)
			{
				High = DoSimpleSub_Unsigned_Mendcode(Mid, { 1 });
				lastMulHigh = false; //跟新的是High,则参与乘法的是Low
			}
			//如果相等 则找到了商 且刚好能除进
			else break;
		} while (DoCompare_Unsigned(Low, High) <= 0);
		//std::cout << "二分除法次数:" << (++binaryCount) << std::endl;
		//刚好能除进 商为Mid 余数为0
		if (tryCmpRes == 0) { return BigIntDivMod(Mid, { 0 }); }
		//不能除进 商为High(向下取整的结果) 余数为 被除数减去mulRes
		//为什么向下取整是取High而不是Low 因为最后一定满足High<Low,且Low-High == 1, 且 High*除数<被除数,Low*除数>被除数
		//如果是向上取整就取Low,向下取整就取High
		//余数结果余数重新计算，因为最后一步可能计算的是Low*被除数 也有可能是 High*被除数
		//最后一次跟新的是High 可以少做一次乘法
		if (lastMulHigh) return BigIntDivMod(High, DoSimpleSub_Unsigned_Mendcode(B1, tryMulRes));
		//最后一次跟新的是Low 还需要计算一次乘法
		return BigIntDivMod(High, DoSimpleSub_Unsigned_Mendcode(B1, DoSimpleMul_Unsigned(High, B2)));
	}
}

// 模拟十进制试商 求商模
BigIntDivMod mpz_int::DoSimpleDivMod_Unsigned_Dec_Trial(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	// 除数不能为0
	if (BigInt_EqualZero(B2)) { throw std::logic_error("DoSimpleDivMod_Unsigned_Dec_Trial invalid divisor zero!"); }
	// 被除数为0 除数不为0 ===> 商0 模0
	if (BigInt_EqualZero(B1)) { return BigIntDivMod({ 0 }, { 0 }); }
	// 被除数为任意 除数为1 ===> 商被除数 模0
	if (DoCompare_Unsigned(B2, { 1 }) == 0) { return BigIntDivMod(B1, { 0 }); }
	//比较被除数和除数
	int inputCmpRes = DoCompare_Unsigned(B1, B2);
	//被除数 == 除数 ===>商1 模0
	if (inputCmpRes == 0) { return BigIntDivMod({ 1 }, { 0 }); }
	//被除数 < 除数 ===>商0 模被除数
	if (inputCmpRes < 0) { return BigIntDivMod({ 0 }, B1); }

	//被除数 > 除数 正常处理
	// 模拟除法 商模结果集
	BigIntBlocks quotientRes, remainderRes;
	quotientRes.reserve(B1.size()); //商不会超过被除数
	remainderRes.reserve(B2.size());//模不会超过除数

	////方法一 暴力逐减法
	////不断作差 直到模小于除数 subCount即为最终商的某1位结果 (效率太低 仅仅做理解)
	//for (const UINT32& block1 : B1)
	//{
	//	UINT32 subCount = 0;
	//	remainderRes.push_back(block1);
	//	while (DoCompare_Unsigned(remainderRes, B2) >= 0)
	//	{
	//		subCount++;
	//		remainderRes = DoSimpleSub_Unsigned(remainderRes, B2);
	//	}
	//	//添加商位 跳过商前方的无效0
	//	if (quotientRes.empty() && subCount == 0) { continue; }
	//	quotientRes.push_back(subCount);
	//	//过程模已经在上面的while循环出结果了
	//}


	//方法二  试商法(通用法 综合效率比较高)
	//这里保证了被除数 > 除数
	UINT64 tryDividend = 0;
	UINT32 tryDivisor = B2.front();
	UINT32 tryQuotient = 0;
	BigIntBlocks tryMul{ 0 };
	int tryCmp = 0;
	size_t b2Size = B2.size();
	//简单证明 索引不会越界的原因 
	//首先这里满足被除数 > 除数
	//当被除数与除数同块数 ===> 一定满足 被除数的首块 >= 除数的首块
	//当被除数首块< 除数首块 ===> 被除数块数一定大于除数块数(即可以放心取后被除数后1个索引)

	//简单证明 tryQuotient一定在UINT32范围内
	//当被除数与除数同块数 UINT32 / UINT32 一定没问题
	//当被除数比除数多1块 UINT64 / UINT32 结果UINT64高32位一定是0即不够除
	for (const UINT32& block1 : B1)
	{
		remainderRes.push_back(block1);
		//清空余数前导0 (中间处理中余数会出现0的情况)
		TrimZero_Inplace(remainderRes);
		//取数块数 < 除数块数 必商0 余自身
		if (remainderRes.size() < b2Size)
		{
			//跳过商前面无效0
			if (!quotientRes.empty()) { quotientRes.push_back({ 0 }); }
			//remainderRes本身即余数
			continue;
		}
		//取数块数 > 除数块数
		//比如 4567 / 555  需要取4567的前2块  取555的前1块 进行估商
		else if (remainderRes.size() > b2Size) { tryDividend = (static_cast<UINT64>(remainderRes[0]) << 32) | remainderRes[1]; }
		//取数块数 == 除数块数 
		//比如456 / 123 取456前1块 取123的前1块 进行估商即可
		else { tryDividend = static_cast<UINT64>(remainderRes[0]); }
		//其实这里保证了商一定是在UINT32范围内的
		tryQuotient = static_cast<UINT32>(tryDividend / tryDivisor);
		// tryQuotient * B2完整除数
		tryMul = DoQuickMul_Unsigned({ tryQuotient }, B2);
		//可能需要修正商 结果可能偏大一点 (修正次数比较少)
		while (DoCompare_Unsigned(tryMul, remainderRes) > 0)
		{
			//这里是大整数 与 小整数乘法 效率还是很高的
			tryQuotient -= 1;
			tryMul = DoQuickMul_Unsigned({ tryQuotient }, B2);
		}
		//跟新商 跳过商前方无效0
		if (tryQuotient != 0 || !quotientRes.empty()) { quotientRes.push_back(tryQuotient); }
		//跟新余数 作差
		DoSimpleSub_Unsigned_Borrow_Inplace(remainderRes, tryMul);
	}

	//保证商 模的结果至少保留1个有效零且不能有多余的有效0
	TrimZero_Inplace(quotientRes);
	TrimZero_Inplace(remainderRes);

	//最终的商余结果集
	return BigIntDivMod(std::move(quotientRes), std::move(remainderRes));
}

// 模拟二进制时尚 求商模
BigIntDivMod mpz_int::DoSimpleDivMod_Unsigned_Bin_Trial(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	// 除数不能为0
	if (BigInt_EqualZero(B2)) { throw std::logic_error("DoSimpleDivMod_Unsigned_Bin_Trial invalid divisor 0!"); }
	// 被除数为0 除数不为0 ===> 商0 模0
	if (BigInt_EqualZero(B1)) { return BigIntDivMod({ 0 }, { 0 }); }
	// 被除数为任意 除数为1 ===> 商被除数 模0
	if (DoCompare_Unsigned(B2, { 1 }) == 0) { return BigIntDivMod(B1, { 0 }); }
	//比较被除数和除数
	int inputCmpRes = DoCompare_Unsigned(B1, B2);
	//被除数 == 除数 ===>商1 模0
	if (inputCmpRes == 0) { return BigIntDivMod({ 1 }, { 0 }); }
	//被除数 < 除数 ===>商0 模被除数
	if (inputCmpRes < 0) { return BigIntDivMod({ 0 }, B1); }

	//bit移位（计算机底层的标准做法）
	BigIntBlocks q{ 0 };
	q.reserve(B1.size());	//商块数不会超过被除数
	BigIntBlocks r(B1);
	BigIntBlocks divisor(B2);
	divisor.reserve(B1.size() + 1);	//试商最多比被除数大一块
	UINT32 shift = 0;
	//左移 直到dividend(r) <= divisor结束循环
	do
	{
		//原地左移
		DoLeftShift_Unsigned_SIMD_Inplace(divisor, 1);
		shift++;
	} while (DoCompare_Unsigned(r, divisor) > 0);

	//商修正 修正次数shift
	while (shift)
	{
		//原地右移
		DoRightShift_Unsigned_SIMD_Inplace(divisor, 1);
		//够则商1 跟新余数
		if (DoCompare_Unsigned(r, divisor) >= 0)
		{
			DoSimpleSub_Unsigned_Borrow_Inplace(r, divisor);
			DoLeftShift_Unsigned_SIMD_Inplace(q, 1);
			DoSimpleAdd_Unsigned_Inplace(q, { 1 });
		}
		//不够则商0 不更新余数
		else { DoLeftShift_Unsigned_SIMD_Inplace(q, 1); }
		shift--;
	}

	TrimZero_Inplace(q);
	TrimZero_Inplace(r);
	return BigIntDivMod(std::move(q), std::move(r));

}

mpz_int mpz_int::SimpleModOnly(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	if (mpz_int::NegativeRule == mpz_int::ToZeroRule) { return  SimpleModOnly_Cpp(mpz1, mpz2); }
	else { return SimpleModOnly_Py(mpz1, mpz2); }
}

// 余数结果向下取整 地板除法求模
mpz_int mpz_int::SimpleModOnly_Py(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	bool cmpRes = mpz1._BigIntBlocks.size() == mpz2._BigIntBlocks.size();
	// 规则和上面的除法规则一模一样
	const BigIntDivMod& divModRes = cmpRes ? DoSimpleDivMod_Unsigned_Dec_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks) : DoSimpleDivMod_Unsigned_Bin_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	const BigIntBlocks& remainderRes = divModRes.second;
	//余数为0 直接返回0
	if (BigInt_EqualZero(remainderRes)) { return MPZ_ZERO; }
	//输入两侧符号相同不用修正结果  且 最终结果符号取决于除数
	if (mpz1._Positive == mpz2._Positive) { return mpz_int(remainderRes, mpz2._Positive); }
	//符号不相同需要修正结果 且 最终结果符号仍取决于除数 不是修正1 而是修正结果为 除数 减去 临时模
	else { return mpz_int(DoSimpleSub_Unsigned_Mendcode(mpz2._BigIntBlocks, remainderRes), mpz2._Positive); }
}

// 余数结果 向0靠齐 靠零除法求模
mpz_int mpz_int::SimpleModOnly_Cpp(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	bool cmpRes = mpz1._BigIntBlocks.size() == mpz2._BigIntBlocks.size();
	// 规则和上面的除法规则一模一样
	const BigIntDivMod& divModRes = cmpRes ? DoSimpleDivMod_Unsigned_Dec_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks) : DoSimpleDivMod_Unsigned_Bin_Trial(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
	const BigIntBlocks& remainderRes = divModRes.second;
	//余数为0 直接返回0
	if (BigInt_EqualZero(remainderRes)) { return MPZ_ZERO; }
	//结果为绝对值求模 符号取决于被除数
	else { return mpz_int(remainderRes, mpz1._Positive); }
}

//快速幂模
mpz_int mpz_int::QuickPowMod(const mpz_int& base, const mpz_int& exp, const mpz_int& mod)
{
	//方法1 直接运算符重载操作 (便于理解 效率略低 多了调用开销)

	//其中一个无效 则输出无效

	/*
	if (!base._Valid || !exp._Valid || !mod._Valid) { return MPZ_INVALID; }
	//模必须是正整数 才有意义
	if (mod._Positive < 0 || mod.equalZero()) { throw std::logic_error("QuickPowMod mod input must be positive!"); }
	//base为0 且mod 不为0 直接输出0
	if (base == MPZ_ZERO) { return MPZ_ZERO; }
	mpz_int Base(base);
	//修正 负数base 输入
	if (Base._Positive < 0) { Base %= mod; }
	if (Base._Positive < 0) { Base += mod; }

	mpz_int Exp(exp);
	mpz_int Res(1);

	while (!Exp.equalZero())
	{
		if (Exp._BigIntBlocks.back() & 1U) { Res = (Base %= mod) * (Res %= mod) % mod; }
		Base = Base * Base % mod;
		//原地右移
		Exp >>= 1;
	}
	return Res;
	*/

	//方法二 直接操作底层的大整数
	//其中一个无效 则输出无效
	if (!base._Valid || !exp._Valid || !mod._Valid) { return MPZ_INVALID; }
	//模必须是正整数 才有意义
	if (mod._Positive < 0 || mod.equalZero()) { throw std::logic_error("QuickPowMod mod input must be positive!"); }
	//base为0 且mod 不为0 直接输出0
	if (base == MPZ_ZERO) { return MPZ_ZERO; }
	//指数暂时只为正数 负数后面再考虑
	//被除数 为 负数 需要补模修正
	if (base._Positive < 0)
	{
		mpz_int M1;
		if (mpz_int::NegativeRule == mpz_int::ToZeroRule) { M1 = base % mod + mod; }
		else { M1 = base % mod; }
		return mpz_int(DoQuickPowMod_Unsigned(M1._BigIntBlocks, exp._BigIntBlocks, mod._BigIntBlocks));
	}
	return mpz_int(DoQuickPowMod_Unsigned(base._BigIntBlocks, exp._BigIntBlocks, mod._BigIntBlocks));
}

mpz_int mpz_int::QuickMulMod_Montgomery(const mpz_int& a, const mpz_int& b, const mpz_int& mod)
{
	//其中一个无效 返回0
	if (!a._Valid || !b._Valid) { return MPZ_INVALID; }
	//除模不能为0
	if (mod.equalZero()) { throw std::logic_error("QuickMulMod_Montgomery mod could not be zero!"); }
	//模必须为正整数
	if (mod._Positive < 0) { { throw std::logic_error("QuickMulMod_Montgomery mod must be positive!"); } }
	//任何数模1 都是0
	if (mod == 1) { return MPZ_ZERO; }

	//修正a,b为正 需要统一修正
	mpz_int A(a), B(b);
	if (A._Positive < 0)
	{
		A %= mod;
		if (A._Positive < 0) { A += mod; }
	}
	if (B._Positive < 0)
	{
		B %= mod;
		if (B._Positive < 0) { B += mod; }
	}

	//方法一
	//根据模判断是否用蒙哥马利域
	//移动块间
	mpz_int R;
	R._Valid = true;
	BigIntBlocks& BigIntR = R._BigIntBlocks;
	const BigIntBlocks& BigIntMod = mod._BigIntBlocks;
	BigIntR.resize(BigIntMod.size(), 0);

	////最前方不为1 只需要移动最前方的块
	if (BigIntMod.front() < 0x80000000)
	{
		UINT32& rFront = BigIntR.front();
		const UINT32& mFront = BigIntMod.front();
		rFront = 1;
		while (rFront < mFront) { rFront <<= 1; }
	}
	//最前方为1 且前方>0x80000000
	else if (BigIntMod.front() > 0x80000000)
	{
		BigIntR.insert(BigIntR.begin(), 1, 1);
	}
	//最前方为1 且前方 == 0x80000000
	else
	{
		bool noZeroFlag = false;
		for (auto it = BigIntMod.begin() + 1; it != BigIntMod.end(); it++)
		{
			if (*it != 0)
			{
				noZeroFlag = true;
				BigIntR.insert(BigIntR.begin(), 1, 1);
				break;
			}
		}
		if (!noZeroFlag) { BigIntR.front() = 0x80000000; }
	}

	//偶数判断
	if (BigInt_IsEven(mod._BigIntBlocks))
	{
		//如果是偶数 且是2次幂
		if (DoCompare_Unsigned(BigIntR, mod._BigIntBlocks) == 0)
		{
			//原地减法
			R -= 1;
			//return (A & R) * (B & R) & R;
			//原地与
			A &= R;
			B &= R;
			//乘法没法原地乘法
			R &= (A * B);
			return R;
		}
		//如果是偶数 但不是2次幂 不能用蒙哥马利域 
		else
		{
			//return (A % R) * (B % R) % R;
			A %= mod;
			B %= mod;
			return (A * B) % mod;
		}
	}

	mpz_int R_minus_1 = R - 1;
	//mod不是二次幂 需要转换到蒙哥马利域
	//求逆元R_inv
	mpz_int R_inv = QuickInverseMod(R, mod);

	//求逆元N_inv
	mpz_int N_inv = QuickInverseMod(mod, R);

	//求N' 可以用 & 替代 % 提高求2次幂模效率

	mpz_int N = (-N_inv) & R_minus_1; //等价 mpz_int N = (-N_inv) % R;
	if (N._Positive < 0) { N += R; }

	//普通域转蒙哥马利区域
	mpz_int A_M = A * R % mod;
	mpz_int B_M = B * R % mod;

	//mpz_int T = A_M * B_M;
	//mpz_int M = T * N % R;
	//mpz_int U = (T + M * mod) / R;

	mpz_int T = A_M * B_M;
	mpz_int M = T * N & R_minus_1; //等价 mpz_int M = T * N % R;
	mpz_int U = (T + M * mod) / R;
	//蒙哥马利域转化普通域
	return U * R_inv % mod;
}

// 通用方法求求幂模
BigIntBlocks mpz_int::DoQuickPowMod_Unsigned(const BigIntBlocks& base, const BigIntBlocks& exp, const BigIntBlocks& mod)
{
	//mod不能为0
	if (BigInt_EqualZero(mod)) { throw std::logic_error("QuickPowMod_Unsigned invalid divisor 0!"); }
	if (BigInt_EqualZero(base))
	{
		//base和exp不能同时为0 即 0^0无意义
		if (BigInt_EqualZero(exp)) { throw std::logic_error("QuickPowMod_Unsigned insignificant operator 0^0!"); }
		//base为0 exp不为0 结果直接为0
		else { return { 0 }; }
	}
	//模1 直接返回0
	if (mod.size() == 1 && mod.front() == 1) { return { 0 }; }
	//方法一 常规方法 (针对所有情况)
	BigIntBlocks Base(base);
	BigIntBlocks Exp(exp);
	BigIntBlocks Res{ 1 };

	//不断获取exp的最低1bit位
	while (!BigInt_EqualZero(Exp))
	{
		if (!BigInt_EqualZero(DoAND_Unsigned(Exp, { 1 })))
		{
			Base = DoSimpleDivMod_Unsigned_Bin_Trial(Base, mod).second;
			Res = DoSimpleDivMod_Unsigned_Bin_Trial(Res, mod).second;
			Res = DoSimpleDivMod_Unsigned_Bin_Trial(DoQuickMul_Unsigned(Base, Res), mod).second;
			//蒙哥马利乘模
			//Res = DoQuickMulMod_Unsigned_Montgomery(Base, Res, mod);
		}
		Base = DoSimpleDivMod_Unsigned_Bin_Trial(DoQuickMul_Unsigned(Base, Base), mod).second;
		//蒙哥马利乘模
		//Base = DoQuickMulMod_Unsigned_Montgomery(Base, Base, mod);
		//原地右移
		DoRightShift_Unsigned_SIMD_Inplace(Exp, 1);
	}
	return Res;

	//方法三 阶order简化 要多求一次阶 其实并不快多少
	//找到一个d 使得 exp^d % mod == 1 ，简化指数 运算 exp = exp % d
}

//欧拉公式简化求幂模
BigIntBlocks mpz_int::DoQuickPowMod_Unsigned_EnsureCoprime(const BigIntBlocks& base, const BigIntBlocks& exp, const BigIntBlocks& mod)
{
	//方法二 欧拉公式简化周期运算(已经可以简化80%了) 最推荐 方法三要多求一次阶 其实并没有快多少 (但是必须满足base,mod互质)
	BigIntBlocks Base(base);
	BigIntBlocks FMod(mod);
	DoSimpleSub_Unsigned_Borrow_Inplace(FMod, { 1 });
	BigIntBlocks Exp(DoSimpleDivMod_Unsigned_Bin_Trial(exp, FMod).second);
	BigIntBlocks Res{ 1 };

	//不断获取exp的最低1bit位
	while (!BigInt_EqualZero(Exp))
	{
		//if (!BigInt_EqualZero(DoAND_Unsigned(Exp, { 1 }))) { Res = DoSimpleDivMod_Unsigned_Bin_Trial(DoQuickMul_Unsigned(Base, Res), mod).second; }
		if (!BigInt_IsEven(Exp))
		{
			Res = DoSimpleDivMod_Unsigned_Bin_Trial(DoQuickMul_Unsigned(Base, Res), mod).second;
			//蒙哥马利乘模算法
			//Res = DoQuickMulMod_Unsigned_Montgomery(Base, Res, mod);
		}
		Base = DoSimpleDivMod_Unsigned_Bin_Trial(DoQuickMul_Unsigned(Base, Base), mod).second;
		//蒙哥马利乘模算法
		//Base = DoQuickMulMod_Unsigned_Montgomery(Base, Base, mod);
		//原地右移
		DoRightShift_Unsigned_SIMD_Inplace(Exp, 1);
	}
	return Res;
}

//乘模 蒙哥马利域
BigIntBlocks mpz_int::DoQuickMulMod_Unsigned_Montgomery(const BigIntBlocks& a, const BigIntBlocks& b, const BigIntBlocks& mod)
{
	return QuickMulMod_Montgomery(mpz_int(a), mpz_int(b), mpz_int(mod))._BigIntBlocks;
}

bool mpz_int::Is_Prime() const
{
	//无效数据 负数 ===》 false
	if (!_Valid || _Positive < 0) { return false; }
	return DoIsPrime_Unsigned(_BigIntBlocks);
}

// 判断互质 只看绝对值即可
bool mpz_int::Is_Coprime(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return false; }
	return DoQuickGCD_Unsigned_EA(mpz1._BigIntBlocks, mpz2._BigIntBlocks) == MPZ_ONE._BigIntBlocks;
}

// gcd只取正 不取负
mpz_int mpz_int::QuickGCD_EA(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	return mpz_int(DoQuickGCD_Unsigned_EA(mpz1._BigIntBlocks, mpz2._BigIntBlocks));
}

// 最大公约数与 逆元
mpz_int mpz_int::QuickGCD_EEA(const mpz_int& a, const mpz_int& b, mpz_int& x)
{
	//有效性判断
	if (!a._Valid || !b._Valid) { return MPZ_INVALID; }
	//gcd输入必须为自然数
	if (a._Positive < 0 || b._Positive < 0 || x._Positive < 0) { throw std::logic_error("QuickGCD_EEA,the inverse input must be positive!"); }

	//栈存放 过程商 a/b  !!!!!!
	std::stack<BigIntBlocks, std::vector<BigIntBlocks>>s;
	if (BigInt_EqualZero(b._BigIntBlocks)) { { throw std::logic_error("QuickGCD_EEA,the mod divisor must not be zero!"); } }
	//求gcd只取绝对值
	BigIntBlocks A = a._BigIntBlocks, B = b._BigIntBlocks;

	while (!BigInt_EqualZero(B))
	{
		//根据两数长度差 动态选择十进制试商 和  二进制试商
		BigIntDivMod divModRes = A.size() == B.size() ? DoSimpleDivMod_Unsigned_Dec_Trial(A, B) : DoSimpleDivMod_Unsigned_Bin_Trial(A, B);
		BigIntBlocks& quotiment = divModRes.first;
		BigIntBlocks& remainder = divModRes.second;
		//压入quotiment 即 A/B 不是A%B!!!!!
		s.push(quotiment); //只存商a/b（逆推逆元需要）
		//跟新a,b ===>b,a%b
		//可以用移动拷贝 stack的push是拷贝副本
		A = std::move(B);
		B = std::move(remainder); //模a%b是顺序递推的
	}

	//推逆元
	mpz_int xn(1), yn(0);
	mpz_int temp_xn(1);
	//逐个出栈
	while (!s.empty())
	{
		temp_xn = xn;
		xn = yn;
		yn = temp_xn - mpz_int(s.top()) * yn;
		s.pop();
	}

	//跟新最终的x,y
	//这里的逆元xn,yn 可能是负的 需要 靠零加模修正
	if (xn._Positive < 0)
	{
		//cpp 靠零除法 多修正一步+mod
		if (mpz_int::NegativeRule == mpz_int::ToZeroRule) { x = xn % b + b; }
		//py 地板除法 模一步修正
		else { x = xn % b; }
	}
	else { x = xn; }
	//以上已经写了运算符重置 故看起来和小整数一样容易
	//返回gcd最大公约数 用来判断是否存在逆元条件
	return mpz_int(A);
}

mpz_int mpz_int::QuickInverseMod(const mpz_int& a, const mpz_int& b)
{
	//if (!a._Valid || !b._Valid) { return MPZ_INVALID; }
	////方法一 逆推法
	//mpz_int x(0);
	////gcd(a,b) == 1 才会存在逆元x = a^-1 % b
	//mpz_int gcdRes = QuickGCD_EEA(a, b, x);
	//if (gcdRes != MPZ_ONE) return MPZ_ZERO;
	//return x;

	if (!a._Valid || !b._Valid) { return MPZ_INVALID; }
	//方法二 正推法
	mpz_int x(0);
	//满足old_r * old_s + r*s = gcd(a,b) 公约数的候选者 当b=0的时候 即为逆元值
	mpz_int old_r(a), r(b);
	mpz_int old_s(1), s(0);
	mpz_int q(0);
	mpz_int swTemp(0);
	while (!r.equalZero())
	{
		q = old_r / r;
		//跟新old_r,r
		swTemp = r; r = old_r - q * r; old_r = swTemp;
		//跟新old_s,s
		swTemp = s; s = old_s - q * s; old_s = swTemp;
	}
	if (old_r != 1) { return MPZ_ZERO; }
	//修正负数 同时保证靠零除法和 地板除法
	if (old_s._Positive < 0) { old_s %= b; }
	if (old_s._Positive < 0) { old_s += b; }
	return old_s;
}

bool mpz_int::DoIs_Coprime_Unsigned(const BigIntBlocks& a, const BigIntBlocks& b)
{
	return DoQuickGCD_Unsigned_EA(a, b) == MPZ_ONE._BigIntBlocks;
}

// 求最大公约数
BigIntBlocks mpz_int::DoQuickGCD_Unsigned_EA(const BigIntBlocks& a, const BigIntBlocks& b)
{
	if (BigInt_EqualZero(a)) { return b; }
	if (BigInt_EqualZero(b)) { return a; }

	size_t aSize = a.size();
	size_t bSize = b.size();

	//其中一个为空 直接返回另一个结果(实际上我保证了输入不可能为空) 省去
	//if (aSize == 0) { return b; }
	//if (bSize == 0) { return a; }
	//方法一 标准除模法
	//范围在UINT64之内 直接用除法求模 效率高 
	if (aSize <= 2 && bSize <= 2)
	{
		UINT64 ua = 0, ub = 0;
		UINT64 ur = 0;
		if (aSize == 1) { ua = static_cast<UINT64>(a.front()); }
		else { ua = (static_cast<UINT64>(a[0]) << 32) | static_cast<UINT64>(a[1]); }
		if (bSize == 1) { ub = static_cast<UINT64>(b.front()); }
		else { ub = (static_cast<UINT64>(b[0]) << 32) | static_cast<UINT64>(b[1]); }
		while (ub != 0)
		{
			ur = ua % ub;
			ua = ub;
			ub = ur;
		}
		return splitUINT64ToBigIntBlocks(ua);
	}

	//方法一
	//BigIntBlocks A(a), B(b);
	//while (!BigInt_EqualZero(B))
	//{
	//	// gcd(a,b) == gcd(b,a%b)
	//	// gcd(0,a) == gcd(a,0) == a
	//	BigIntBlocks r = DoSimpleDivMod_Unsigned_Manual(A, B).second;
	//	A = std::move(B);
	//	B = std::move(r);
	//}
	//return A;


	////方法二 纯减法 代替求模 没有求模
	//BigIntBlocks A(a), B(b);
	//int cmpRes = 0;
	//while ((cmpRes = DoCompare_Unsigned(A, B) != 0))
	//{
	//	if (cmpRes < 0) { B = DoSimpleSub_Unsigned(B, A); }
	//	else if (cmpRes > 0) { A = DoSimpleSub_Unsigned(A, B); }
	//}
	////当A == B时就是最终的gcd结果
	//return A;

	//方法三 Stein 算法 仅仅通过移位和减法 替代求模(数据越大效率越明显)
	BigIntBlocks A(a), B(b);
	UINT32 commonPow = 0;
	int cmpRes = 0;
	//公共2进制约数 (用于最后一步的修正)
	while (BigInt_IsEven(A) && BigInt_IsEven(B))
	{
		//原地右移
		DoRightShift_Unsigned_SIMD_Inplace(A, 1);
		DoRightShift_Unsigned_SIMD_Inplace(B, 1);
		commonPow++;
	}

	//一定会出现相等的情况 相等结果即为公约数 << commonPow
	while ((cmpRes = DoCompare_Unsigned(A, B)) != 0)
	{
		while (BigInt_IsEven(A)) { DoRightShift_Unsigned_SIMD_Inplace(A, 1); }
		while (BigInt_IsEven(B)) { DoRightShift_Unsigned_SIMD_Inplace(B, 1); }
		cmpRes = DoCompare_Unsigned(A, B);
		if (cmpRes < 0) { DoSimpleSub_Unsigned_Borrow_Inplace(B, A); }
		else if (cmpRes > 0) { DoSimpleSub_Unsigned_Borrow_Inplace(A, B); }
		else { break; }
	}
	//修正<<commonPow
	DoLeftShift_Unsigned_SIMD_Inplace(A, commonPow);
	return A;
}


//无符号数比较
int mpz_int::DoCompare_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	// 输入的参数一定是有效的 不对外提供 仅开发者自己调用
	size_t size1 = B1.size(), size2 = B2.size();
	// 都不是0 先比较数量相同的情况
	if (size1 == size2)
	{
		for (size_t i = 0; i < size1; i++)
		{
			// 找到一块不相等的块 出比较结构
			if (B1[i] < B2[i]) { return -1; }
			else if (B1[i] > B2[i]) { return 1; }
		}
		// 没有找到不相等的 即全相等 直接返回0
		return 0;
	}
	// 两块数量不相等  只需要比较块数量即可
	// 左侧块小 数小
	else if (size1 < size2) { return -1; }
	// 左侧快大 数大
	else { return 1; }
}

bool mpz_int::Lower(const mpz_int& mpz1, const mpz_int& mpz2)
{
	// 其中一个无效 结果都是false
	if (!mpz1._Valid || !mpz2._Valid) { return false; }
	// 符号位相同
	if (mpz1._Positive == mpz2._Positive)
	{
		// 都为正 数值大 则大
		if (mpz1._Positive == 1) { return DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks) < 0; }
		// 都为负 数值大 则小
		else { return DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks) >= 0; }
	}
	// 符号位不相同 当左侧<0  右侧>=0 返回真
	else { return mpz1._Positive < 0; }
	return false;
}

bool mpz_int::LowerOrEqual(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return false; }
	return !Greater(mpz1, mpz2);
}

bool mpz_int::Greater(const mpz_int& mpz1, const mpz_int& mpz2)
{
	// 其中一个无效 结果都是false
	if (!mpz1._Valid || !mpz2._Valid) { return false; }
	// 符号位相同
	if (mpz1._Positive == mpz2._Positive)
	{
		// 都为正 数值大 则大
		if (mpz1._Positive > 0) { return DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks) > 0; }
		// 都为负 数值大 则小
		else { return DoCompare_Unsigned(mpz1._BigIntBlocks, mpz2._BigIntBlocks) <= 0; }
	}
	// 符号位不相同 当左侧>=0  右侧<0 返回真
	else { return mpz1._Positive >= 0; }
	return false;
}

bool mpz_int::GreaterOrEqual(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return false; }
	return !Lower(mpz1, mpz2);
}

bool mpz_int::Equal(const mpz_int& mpz1, const mpz_int& mpz2)
{		//有效性一致性 符号一致性 每一块数据一致性
		//构造函数 或者运算操作的时候 会自动去除前面多余的0 vector容器已经重载了==运算符
	return mpz1._Valid && mpz2._Valid && mpz1._Positive == mpz2._Positive && mpz1._BigIntBlocks == mpz2._BigIntBlocks;
}

bool mpz_int::NotEqual(const mpz_int& mpz1, const mpz_int& mpz2)
{
	return !Equal(mpz1, mpz2);
}

BigIntBlocks mpz_int::DoLeftShift_Unsigned(const BigIntBlocks& B, UINT32 shift)
{
	BigIntBlocks BB(B);
	DoLeftShift_Unsigned_Inplace(BB, shift);
	return BB;
}

void mpz_int::DoLeftShift_Unsigned_Inplace(BigIntBlocks& B, UINT32 shift)
{
	// 特殊情况：移位0位或数值为0，不做任何操作
	if (shift == 0 || BigInt_EqualZero(B)) { return; }
	// 按当前位数移位需要进行位扩展  补高位
	// 操作块
	// 块间移位
	UINT32 blockSizeShift = shift / 32;
	// 剩余块内移位
	UINT32 remainsShift = shift % 32;
	// 在尾部添加blockSizeShift个0 表示移动的blockSizeShift个大块
	B.insert(B.end(), blockSizeShift, 0);

	//方法1
	//// 迭代器遍历 !!!这种方法左移必须从低位往高位遍历 否则低位的数据会被溢出忽略掉!!!
	//if (remainsShift != 0)
	//{
	//	// 先在首部添加1个0 为了内部小移位 0-31位数 一块足够
	//	B.insert(B.begin(), 1, 0);
	//	UINT64 mixRes = 0;
	//	UINT32 carry = 0;
	//	// 新填充的末尾0块 逆向迭代器+1 是往左遍历
	//	for (auto it = B.rbegin(); it != B.rend(); it++)
	//	{
	//		// 将移位结果拆分为当前索引输出 与 下个进位输入
	//		// 低32位作为当前结果 高32位作为下一块的进位
	//		mixRes = static_cast<UINT64>(*it) << remainsShift;
	//		// 跟新当前索引结果
	//		*it = static_cast<UINT32>(mixRes) | carry;
	//		// 跟新进位
	//		carry = static_cast<UINT32>(mixRes >> 32);
	//	}
	//}

	//方法2
	if (remainsShift != 0)
	{
		// 先在首部添加1个0 为了内部小移位 0-31位数 一块足够
		B.insert(B.begin(), 1, 0);
		//处理前n-1块
		for (size_t i = 0; i < B.size() - 1; i++)
		{
			{ B[i] = (B[i] << remainsShift) | (B[i + 1] >> (32 - remainsShift)); }
		}
		//单独处理最后一块 减少循环
		B[B.size() - 1] <<= remainsShift;
	}
	// 去除前方无效0 如果全0 保留1个0
	TrimZero_Inplace(B);
}

BigIntBlocks mpz_int::DoRightShift_Unsigned(const BigIntBlocks& B, UINT32 shift)
{
	// 不改变原始数据
	BigIntBlocks BB(B);
	DoRightShift_Unsigned_Inplace(BB, shift);
	return BB;
}

void mpz_int::DoRightShift_Unsigned_Inplace(BigIntBlocks& B, UINT32 shift)
{
	// 特殊情况：移位0位或数值为0，直接返回自身
	if (shift == 0 || BigInt_EqualZero(B)) { return; }
	// 超出右移位数 直接返回0
	if (shift >= B.size() * 32)
	{
		B = { 0 };
		return;
	}
	// 舍低位 高位不补0
	// 不改变原始数据
	// 块间移位
	UINT32 blockSizeShift = shift / 32;
	// 剩余块内移位
	UINT32 remainsShift = shift % 32;
	// 舍去末尾blockSizeShift个块
	B.erase(B.end() - blockSizeShift, B.end());

	//// 方法1 这种方法右移必须从高低往低位处理 否则高位的数据会被溢出忽略掉
	//if (remainsShift != 0) {
	//	UINT32 carry = 0;
	//	for (auto it = B.begin(); it != B.end(); it++)
	//	{
	//		UINT32 originVal = *it;
	//		// 以块内右移4位为例 到中间某个索引
	//		// 右移高4位空出来了 需要用上一层的carry << (32-4) 填充这个4位高位
	//		// 右移溢出的4位 这个4位 用val & ((1U << 4) -1) 作为carry
	//		*it = (*it >> remainsShift) | (carry << (32 - remainsShift));
	//		// 跟新carry 需要构造掩码 掩码公式 比如共32位 需要保留低4位 则 (1U << 4) -1 这样后四位全是1 其余全0
	//		//  val & mask 则 只保留了低4位
	//		carry = originVal & ((1U << remainsShift) - 1);
	//	}
	//}

	if (remainsShift != 0)
	{
		//处理后n-1块
		for (size_t i = B.size() - 1; i > 0; i--)
		{
			B[i] = (B[i] >> remainsShift) | (B[i - 1] << (32 - remainsShift));
		}
		//单独处理第0块
		B[0] >>= remainsShift;
	}
	// 去除前方无效0 如果全0 保留1个0
	TrimZero_Inplace(B);
}

//有符号数，需要用补码修正模拟计算机底层 ADN OR XOR ~
//与 或 异或 取反
mpz_int mpz_int::AND(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	BigIntBlocks B1(mpz1._BigIntBlocks), B2(mpz2._BigIntBlocks);
	//负数一定要进行符号位扩展!!!!!否则就是错的结果!!!!!!
	//要嘛前方先填充0 再求补码
	//要嘛先求补码 再前方填充1
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	//结果是对的 但还需要修正成真值 需要模拟计算机的符号位1
	BigIntBlocks andRes = DoAND_Unsigned(B1, B2);
	//当两个数都是负数 即计算机底层的高位符号1 则需要修正负数为真值
	if (mpz1._Positive == -1 && mpz2._Positive == -1)
	{
		DoQuickTwo_Complement_Inplace(andRes);
		return mpz_int(andRes, -1);
	}
	//只要有一个是正数 即计算机底层的高位符号0 则无需修正本身就是真值
	else { return mpz_int(andRes); }
}

BigIntBlocks mpz_int::DoAND_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	////方法一 拷贝对齐
	////不破坏原始数据
	//BigIntBlocks BB1(B1), BB2(B2);
	////对齐
	//BigIntAlign_Replace(BB1, BB2);
	//BigIntBlocks BB3;
	//BB3.reserve(BB1.size());
	//for (size_t i = 0; i < BB1.size(); i++) { BB3.push_back(BB1[i] & BB2[i]); }
	//mpz_int::TrimZero_Replace(BB3);
	//return BB3;

	//方法二 只做原始数据对齐的运算 多余部分直接舍去(必定是无效0)
	// 0与任何数做与运算等于0
	//时空效率都比方法一高 但是边界判断要求高些
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t minSize = std::min(b1Size, b2Size);
	size_t b1Idx = b1Size - minSize, b2Idx = b2Size - minSize;
	BigIntBlocks andRes;
	//预留长度较小的
	andRes.reserve(minSize);

	//剩余部分求AND 索引已经对齐了
	while (b1Idx < b1Size)
	{
		andRes.push_back(B1[b1Idx++] & B2[b2Idx++]);
	}
	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(andRes);
	return andRes;
}

void mpz_int::AND_Inplace(mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { mpz1 = MPZ_INVALID; }
	BigIntBlocks& B1 = mpz1._BigIntBlocks;
	BigIntBlocks B2(mpz2._BigIntBlocks);
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	DoAND_Unsigned_Inplace(B1, B2);
	if (mpz1._Positive < 0 && mpz2._Positive < 0)
	{
		DoQuickTwo_Complement_Inplace(B1);
	}
	else { mpz1._Positive = 1; }
	TrimZero_Inplace(B1);
}

void mpz_int::DoAND_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t minSize = std::min(b1Size, b2Size);
	size_t b1Idx = b1Size - minSize, b2Idx = b2Size - minSize;
	//剩余部分求AND 索引已经对齐了
	while (b1Idx < b1Size)
	{
		B1[b1Idx++] &= B2[b2Idx++];
	}

	//去除B1超出计算长度的部分 （如果B1小就不会去除）
	B1.erase(B1.begin(), B1.begin() + b1Size - minSize);

	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(B1);
}

mpz_int mpz_int::OR(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	BigIntBlocks B1(mpz1._BigIntBlocks), B2(mpz2._BigIntBlocks);
	//负数一定要进行符号位扩展!!!!!否则就是错的结果!!!!!!
	//要嘛前方先填充0 再求补码
	//要嘛先求补码 再前方填充1
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	//结果是对的 但还需要修正成真值 需要模拟计算机的符号位1
	BigIntBlocks orRes = DoOR_Unsigned(B1, B2);
	//只要有一个负号 即底层的高位符号1 则需要修正负数为真值
	if (mpz1._Positive < 0 || mpz2._Positive < 0)
	{
		DoQuickTwo_Complement_Inplace(orRes);
		return mpz_int(orRes, -1);
	}
	//都是正号 即底层的高位符号0 则无需修正正数 原本就是真值
	else { return mpz_int(orRes); }
}

BigIntBlocks mpz_int::DoOR_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	////方法一 拷贝对齐
	////不破坏原始数据
	//BigIntBlocks BB1(B1), BB2(B2);
	////对齐
	//BigIntAlign_Replace(BB1, BB2);
	//BigIntBlocks BB3;
	//BB3.reserve(BB1.size());
	//for (size_t i = 0; i < BB1.size(); i++) { BB3.push_back(BB1[i] | BB2[i]); }
	//mpz_int::TrimZero_Replace(BB3);
	//return BB3;

	//方法二 只做原始数据对齐的运算 多余部分直接填充多出的部分
	//0与任何数或运算 等于数自身
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t b1Idx = 0, b2Idx = 0;
	size_t diffSize = 0;
	BigIntBlocks orRes;
	//B1大
	if (b1Size >= b2Size)
	{
		diffSize = b1Size - b2Size;
		//跳过B1前方多余内容
		b1Idx += diffSize;
		//预留大小为b1Size
		orRes.reserve(b1Size);
		//将B1前方多余内容直接拷贝到andRes前方
		orRes.insert(orRes.end(), B1.begin(), B1.begin() + diffSize);
	}
	//B2大
	else
	{
		diffSize = b2Size - b1Size;
		//跳过B2前方多余内容
		b2Idx += diffSize;
		//预留大小为b2Size
		orRes.reserve(b2Size);
		//将B2前方多余内容直接拷贝到andRes前方
		orRes.insert(orRes.end(), B2.begin(), B2.begin() + diffSize);
	}

	//剩余部分求OR 索引已经对齐了
	while (b1Idx < b1Size)
	{
		orRes.push_back(B1[b1Idx++] | B2[b2Idx++]);
	}
	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(orRes);
	return orRes;
}

void mpz_int::OR_Inplace(mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { mpz1 = MPZ_INVALID; }
	BigIntBlocks& B1 = mpz1._BigIntBlocks;
	BigIntBlocks B2(mpz2._BigIntBlocks);
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	//结果是对的 但还需要修正成真值 需要模拟计算机的符号位1
	DoOR_Unsigned_Inplace(B1, B2);
	//只要有一个负号 即底层的高位符号1 则需要修正负数为真值
	if (mpz1._Positive < 0 || mpz2._Positive < 0)
	{
		DoQuickTwo_Complement_Inplace(B1);
		mpz1._Positive = -1;
	}
	//两个都是正号 无需修正 本身就是真值
	TrimZero_Inplace(B1);
}

void mpz_int::DoOR_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t b1Idx = 0, b2Idx = 0;
	size_t diffSize = 0;
	//B1大
	if (b1Size >= b2Size)
	{
		diffSize = b1Size - b2Size;
		//跳过B1前方多余内容
		b1Idx += diffSize;
	}
	//B2大
	else
	{
		diffSize = b2Size - b1Size;
		//跳过B2前方多余内容
		b2Idx += diffSize;
	}
	//剩余部分求OR 索引已经对齐了
	while (b1Idx < b1Size)
	{
		B1[b1Idx++] |= B2[b2Idx++];
	}

	//如果B2大 还需要将B2多余部分拷贝到B1前面
	if (b1Size < b2Size)
	{
		B1.reserve(B2.size());
		B1.insert(B1.begin(), B2.begin(), B2.begin() + diffSize);
	}

	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(B1);
}

mpz_int mpz_int::XOR(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	BigIntBlocks B1(mpz1._BigIntBlocks), B2(mpz2._BigIntBlocks);
	//负数一定要进行符号位扩展!!!!!否则就是错的结果!!!!!!
	//要嘛前方先填充0 再求补码
	//要嘛先求补码 再前方填充1
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	//结果是对的 但还需要修正成真值 需要模拟计算机的符号位1
	BigIntBlocks xorRes = DoXOR_Unsigned(B1, B2);
	//当两个数符号位不相同 即计算机底层的高位符号1 和 0 则需要修正负数为真值
	if (mpz1._Positive != mpz2._Positive)
	{
		DoQuickTwo_Complement_Inplace(xorRes);
		return mpz_int(xorRes, -1);
	}
	//符号位相同 即输出符号位0正 无需修正即为真值
	return mpz_int(xorRes);
}

BigIntBlocks mpz_int::DoXOR_Unsigned(const BigIntBlocks& B1, const BigIntBlocks& B2)
{
	////方法一 拷贝对齐
	////不破坏原始数据
	//BigIntBlocks BB1(B1), BB2(B2);
	////对齐
	//BigIntAlign_Replace(BB1, BB2);
	//BigIntBlocks BB3;
	//BB3.reserve(BB1.size());
	//for (size_t i = 0; i < BB1.size(); i++) { BB3.push_back(BB1[i] ^ BB2[i]); }
	//mpz_int::TrimZero_Replace(BB3);
	//return BB3;

	//方法二 只做原始数据对齐的运算 多余部分直接填充多出的部分
	//0与任何数做异或运算 等于数自身
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t b1Idx = 0, b2Idx = 0;
	size_t diffSize = 0;
	BigIntBlocks xorRes;
	//B1大
	if (b1Size >= b2Size)
	{
		diffSize = b1Size - b2Size;
		//跳过B1前方多余内容
		b1Idx += diffSize;
		//预留大小为b1Size
		xorRes.reserve(b1Size);
		//将B1前方多余内容直接拷贝到andRes前方
		xorRes.insert(xorRes.end(), B1.begin(), B1.begin() + diffSize);
	}
	//B2大
	else
	{
		diffSize = b2Size - b1Size;
		//跳过B2前方多余内容
		b2Idx += diffSize;
		//预留大小为b2Size
		xorRes.reserve(b2Size);
		//将B2前方多余内容直接拷贝到andRes前方
		xorRes.insert(xorRes.end(), B2.begin(), B2.begin() + diffSize);
	}

	//剩余部分求XOR 索引已经对齐了
	while (b1Idx < b1Size)
	{
		xorRes.push_back(B1[b1Idx++] ^ B2[b2Idx++]);
	}
	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(xorRes);
	return xorRes;
}

void mpz_int::XOR_Inplace(mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { mpz1 = MPZ_INVALID; }
	BigIntBlocks& B1 = mpz1._BigIntBlocks;
	BigIntBlocks B2(mpz2._BigIntBlocks);
	size_t maxSize = std::max(B1.size(), B2.size());
	if (mpz1._Positive < 0)
	{
		B1.reserve(maxSize);
		B1.insert(B1.begin(), maxSize - B1.size(), 0);
		DoQuickTwo_Complement_Inplace(B1);
	}
	if (mpz2._Positive < 0)
	{
		B2.reserve(maxSize);
		B2.insert(B2.begin(), maxSize - B2.size(), 0);
		DoQuickTwo_Complement_Inplace(B2);
	}
	DoXOR_Unsigned_Inplace(B1, B2);
	if (mpz1._Positive != mpz2._Positive)
	{
		DoQuickTwo_Complement_Inplace(B1);
		mpz1._Positive = -1;
	}
	else { mpz1._Positive = 1; }
	TrimZero_Inplace(B1);
}

void mpz_int::DoXOR_Unsigned_Inplace(BigIntBlocks& B1, const BigIntBlocks& B2)
{
	size_t b1Size = B1.size(), b2Size = B2.size();
	size_t b1Idx = 0, b2Idx = 0;
	size_t diffSize = 0;

	//B1大
	if (b1Size >= b2Size)
	{
		diffSize = b1Size - b2Size;
		//跳过B1前方多余内容
		b1Idx += diffSize;
	}
	//B2大
	else
	{
		diffSize = b2Size - b1Size;
		//跳过B2前方多余内容
		b2Idx += diffSize;
	}
	//剩余部分求OR 索引已经对齐了
	while (b1Idx < b1Size)
	{
		B1[b1Idx++] ^= B2[b2Idx++];
	}

	//如果B2大 还需要将B2多余部分拷贝到B1前面
	if (b1Size < b2Size)
	{
		B1.reserve(B2.size());
		B1.insert(B1.begin(), B2.begin(), B2.begin() + diffSize);
	}

	//清空前方多余无效0 （即便andRes为空 TrimZero_Replace也会填充1个0）
	TrimZero_Inplace(B1);
}

std::ostream& operator<<(std::ostream& sout, const mpz_int& mpz)
{
	if (!mpz._Valid)
	{
		sout << "Invalid mpz!";
		return sout;
	}
	// 3. 输出符号位
	if (mpz._Positive < 0) { sout << '-'; }

	// 4. 按格式输出
	if (mpz_int::OutputFormat == mpz_int::DecFormat) { sout << mpz.Dec(); }
	else { sout << mpz.Hex(); }
	return sout;
}

BigIntBlocks mpz_int::DoNOT_Unsigned(const BigIntBlocks& B)
{
	BigIntBlocks BB(B);
	for (auto& num : BB) { num = ~num; }
	mpz_int::TrimZero_Inplace(BB);
	return BB;
}

void mpz_int::MpzAlign_Inplace(mpz_int& mpz1, mpz_int& mpz2)
{
	mpz_int::BigIntAlign_Inplace(mpz1._BigIntBlocks, mpz2._BigIntBlocks);
}

void mpz_int::BigIntAlign_Inplace(BigIntBlocks& B1, BigIntBlocks& B2)
{
	//size_t maxSize = Max(B1.size(), B2.size());
	//while (B1.size() < maxSize) { B1.insert(B1.begin(), 0); }
	//while (B2.size() < maxSize) { B2.insert(B2.begin(), 0); }
	size_t diffSize = 0;
	//这个三条分支语句 底层的汇编只会执行1次cmp比较
	if (B1.size() > B2.size())
	{
		diffSize = B1.size() - B2.size();
		B2.reserve(B2.size() + diffSize);
		B2.insert(B2.begin(), diffSize, 0);
	}
	else if (B1.size() < B2.size())
	{
		diffSize = B2.size() - B1.size();
		B1.reserve(B1.size() + diffSize);
		B1.insert(B1.begin(), diffSize, 0);
	}
}

mpz_int mpz_int::QuickTwo_Complement(const mpz_int& mpz)
{
	if (!mpz._Valid) { return MPZ_INVALID; }
	if (mpz._Positive == 1) return mpz;
	else { return mpz_int(DoQuickTwo_Complement(mpz._BigIntBlocks)); }
}

BigIntBlocks mpz_int::DoQuickTwo_Complement(const BigIntBlocks& B)
{
	//0的补码也是0
	if (mpz_int::BigInt_EqualZero(B)) return { 0 };
	size_t targetBlockIdx = B.size() - 1;
	// 从右往前找到第一个非0块 左侧索引为0
	while (targetBlockIdx != SIZE_MAX && B[targetBlockIdx] == 0) { targetBlockIdx--; }
	// 全0 的补码也是全0
	if (targetBlockIdx == SIZE_MAX) { return { 0 }; }
	// 大整数块
	BigIntBlocks twoBlocksRes;
	twoBlocksRes.reserve(B.size());
	// targetBlockIdx 左侧全取反
	for (size_t i = 0; i < targetBlockIdx; i++) { twoBlocksRes.push_back(~B[i]); }
	// 从右往左找到第一个'1'bit 右侧索引为0 一定会存在!!!

	////方法1 移动last_of_nozero
	//int bitIdx = 0;
	//UINT32 last_of_nozero = B[targetBlockIdx];
	//// bitIdx <= 31 条件也能省略 检索到bit是1
	//while (((last_of_nozero >> bitIdx) & 1U) == 0) { bitIdx++; }
	//// 单独处理blockIdx索引对应的值 构造掩码左侧全0 右侧包括本身为1
	//// 全 0 补码也是全0 不可能出现全0 前面已经处理过了
	//UINT32 mask = static_cast<UINT32>(0xFFFFFFFF << (bitIdx + 1)) & 0xFFFFFFFF;

	//方法2 
	// 只需要移动 1  找到bit的1 所在的位置再构造掩码 
	// 比上面的上方1简单的多 效率也越高
	UINT32 last_of_nozero = B[targetBlockIdx];
	UINT32 bitPos = 1;
	while ((bitPos & last_of_nozero) == 0) { bitPos <<= 1; }
	UINT32 mask = ~(bitPos | (bitPos - 1));

	// 左侧取反 右侧包括自身保留
	twoBlocksRes.push_back(last_of_nozero ^ mask);

	// blockIdx 右侧全不变
	size_t bBize = B.size();

	for (size_t j = targetBlockIdx + 1; j < bBize; j++) { twoBlocksRes.push_back(B[j]); }
	return twoBlocksRes;
}

void mpz_int::DoQuickTwo_Complement_Inplace(BigIntBlocks& B)
{
	//0的补码也是0
	if (BigInt_EqualZero(B)) { return; }
	size_t targetBlockIdx = B.size() - 1;
	// 从右往前找到第一个非0块 左侧索引为0 这个targetBlockIdx != SIZE_MAX条件可以省略 上面保证了B不等于0
	while (B[targetBlockIdx] == 0) { targetBlockIdx--; }
	// targetBlockIdx 左侧全取反
	for (size_t i = 0; i < targetBlockIdx; i++) { B[i] = ~B[i]; }
	// 从右往左找到第一个'1'bit 右侧索引为0 一定会存在!!!

	// 只需要移动 1  找到bit的1 所在的位置再构造掩码 
	// 比上面的上方1简单的多 效率也越高
	UINT32 last_of_nozero = B[targetBlockIdx];
	UINT32 bitPos = 1;
	while ((bitPos & last_of_nozero) == 0) { bitPos <<= 1; }
	UINT32 mask = ~(bitPos | (bitPos - 1));

	// 左侧取反 右侧包括自身保留
	B[targetBlockIdx] = last_of_nozero ^ mask;

	//// blockIdx 右侧全不变
	//size_t bBize = B.size();
	//for (size_t j = targetBlockIdx + 1; j < bBize; j++) { B[j] = B[j]; }
}

BigIntBlocks mpz_int::GetHighBlocks(const BigIntBlocks& B, size_t _Count)
{
	//本身为0 返回0
	if (BigInt_EqualZero(B)) { return { 0 }; }
	//大于等于自身块数量 返回自身
	if (_Count >= B.size()) { return B; }
	//截取前_Count块
	return BigIntBlocks(B.begin(), B.begin() + _Count);
}

BigIntBlocks mpz_int::GetLowBlocks(const BigIntBlocks& B, size_t _Count)
{
	if (BigInt_EqualZero(B)) { return { 0 }; }
	if (_Count >= B.size()) { return B; }
	//截取后_Count块
	return BigIntBlocks(B.end() - _Count, B.end());
}

bool mpz_int::DoIsPrime_Unsigned(const BigIntBlocks& B)
{
	size_t bSize = B.size();
	if (bSize == 1 && B.front() <= 2) { return false; }
	//static const UINT32 small_primes[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37 };
	static const UINT32 small_primes[16] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53 };
	size_t sSize = sizeof(small_primes) / sizeof(small_primes[0]);
	//过滤80%的合数
	for (size_t i = 0; i < sSize; i++) {
		if (BigInt_EqualZero(DoSimpleDivMod_Unsigned_Bin_Trial(B, { small_primes[i] }).second))
		{
			return DoCompare_Unsigned(B, { small_primes[i] }) == 0;
		}
	}
	//将B 分解成 d * 2^s
	BigIntBlocks d = DoSimpleSub_Unsigned_Mendcode(B, { 1 });
	BigIntBlocks n_minus_1(d);
	size_t s = 0;;
	BigIntBlocks x;
	BigIntBlocks a;
	while (BigInt_IsEven(d))
	{
		DoRightShift_Unsigned_SIMD_Inplace(d, 1);
		s++;
	}
	//米勒-罗宾 素数测试
	for (size_t i = 0; i < sSize; i++)
	{
		a = { small_primes[i] };
		if (DoCompare_Unsigned(a, B) >= 0) { continue; }
		x = DoQuickPowMod_Unsigned(a, d, B);
		if (DoCompare_Unsigned(x, { 1 }) == 0 || DoCompare_Unsigned(x, n_minus_1) == 0) { continue; }
		bool flag = false;
		for (size_t j = 0; j < s - 1; j++)
		{
			x = DoQuickPowMod_Unsigned(x, { 2 }, B);
			if (DoCompare_Unsigned(x, n_minus_1) == 0)
			{
				flag = true;
				break;
			}
		}
		if (!flag) { return false; }
	}
	return true;
}

MpzPairKey mpz_int::GenPairKey_Coprime(UINT32 lModeBit)
{
	//全项目只会初始化一次随机数据引擎
	static std::mt19937 randomEngine(std::random_device{}());
	//保证最高有效位一定是1
	std::uniform_int_distribution<UINT32> frontDist(0x80000000, UINT32_MAX);
	//剩余块 不影响任意数据
	std::uniform_int_distribution<UINT32> exceptFrontDist(0, UINT32_MAX);
	UINT32 blockSize = (lModeBit + 31) / 32;
	BigIntBlocks BigIntPubKey, BigIntPriKey;
	BigIntPubKey.resize(blockSize, 0);
	BigIntPriKey.resize(blockSize, 0);
	int count = 0;
	do
	{
		//生成blockSize个UINT32 保证第0位不为0
		BigIntPubKey[0] = frontDist(randomEngine);
		BigIntPriKey[0] = frontDist(randomEngine);
		for (UINT32 i = 1; i < blockSize; i++)
		{
			BigIntPubKey[i] = exceptFrontDist(randomEngine);
			BigIntPriKey[i] = exceptFrontDist(randomEngine);
		}
		//back返回的是& 故可以直接赋值
		auto& PubKeyBack = BigIntPubKey.back();
		auto& PriKeyBack = BigIntPriKey.back();
		//避免连续性斐波那契数据 修正back尽量不连续
		//使得两数差异大于等于2位
		while ((PubKeyBack ^ PriKeyBack) < 0x10)
		{
			PubKeyBack = exceptFrontDist(randomEngine);
			PriKeyBack = exceptFrontDist(randomEngine);
		}
		count++;
		//且必须保证这两个大整数是互质的
	} while (!DoIs_Coprime_Unsigned(BigIntPubKey, BigIntPriKey));
	std::cout << "重新生成互质密钥次数:" << count << std::endl;
	return MpzPairKey(mpz_int(BigIntPubKey), mpz_int(BigIntPriKey));
}

void mpz_int::GenPairKey_Coprime(UINT32 lModeBit, mpz_int& PubKey, mpz_int& PriKey)
{
	MpzPairKey pairKey = GenPairKey_Coprime(lModeBit);
	PubKey = std::move(pairKey.first);
	PriKey = std::move(pairKey.second);
}

BigIntStr mpz_int::Dec() const
{
	if (equalZero()) { return "0"; }
	// 即不断的模10 最终将结果逆转
	BigIntStr decRes;
	BigIntBlocks blocksRemains(_BigIntBlocks);
	// 当且仅当BigIntBlocks只剩一块0 终止循环
	while (blocksRemains.size() > 1 || blocksRemains[0] != 0)
	{
		UINT64 remainderProc = 0, quotientProc = 0;
		UINT64 currentVal = 0;
		BigIntBlocks quotientRes;
		for (const auto& perVal : blocksRemains)
		{
			// procVal = 上一层的余数*权重(2^32) + 当前数值
			currentVal = perVal + (remainderProc << 32);
			// 跟新商
			quotientProc = currentVal / 10;
			// 跟新余数
			remainderProc = currentVal % 10;
			// 第一个有效数之前的0都是无效 不添加
			if (quotientRes.empty() && quotientProc == 0) { continue; }
			// valProc可能会超出UINT32_MAX 但是单个商块quotient一定不会超出UINT32_MAX
			quotientRes.push_back(static_cast<UINT32>(quotientProc));
		}
		// 处理商全0的情况
		if (quotientRes.empty()) { quotientRes.push_back(0); }
		// 添加余数  余数一定在'0'-'9'之间
		decRes.push_back(static_cast<BYTE>(remainderProc) + '0');
		// 跟新商 进行下一次模10运算
		blocksRemains = quotientRes;
	}
	// 逆转结果
	std::reverse(decRes.begin(), decRes.end());
	TrimZero_Inplace(decRes, 10);
	return decRes;
}

BigIntStr mpz_int::Hex() const
{
	if (equalZero()) {
		return "00";
	}
	BigIntStr hexRes = toString(_BigIntBlocks[0], 16);
	// 预分配总容量：避免多次扩容
	hexRes.reserve(hexRes.size() + (_BigIntBlocks.size() - 1) * 8);
	size_t bSize = _BigIntBlocks.size();
	for (size_t i = 1; i < bSize; i++) {
		BigIntStr perVal = toString(_BigIntBlocks[i], 16);
		// 使用insert方法 避免创建临时对象的开销
		perVal.insert(perVal.begin(), 8 - perVal.size(), '0');
		hexRes += perVal;
	}
	return hexRes;
}

// ===================== SIMD优化相关 =====================
// 基础无进位块加法（AVX2/SSE2优化）
void mpz_int::AddNoCarry_AVX2(const UINT32* A, const UINT32* B, UINT32* _Dst, size_t _Count)
{
	if (!A || !B || !_Dst) { return; }

	std::size_t i = 0;
	// AVX2：256位寄存器 = 4个UINT32，指令集无关
	for (; i + 7 < _Count; i += 8) {
		/*
		1.CPU SIMD 指令集的专用寄存器类型 __m256i 对应CPU里面的256bit的宽寄存器，可以一次性处理8个UINT32 专门处理整数
		2.用 AVX2 指令（__m256i）批量加 8 个元素（最快）
		3.总结就是根据需要处理的数据的块数,选择256,128或者普通寄存器,溢出单独考虑
		*/
		__m256i va = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(A + i));
		__m256i vb = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(B + i));
		__m256i vsum = _mm256_add_epi32(va, vb);
		_mm256_storeu_si256(reinterpret_cast<__m256i*>(_Dst + i), vsum);
	}
	// SSE2兼容：处理剩余块（适配低版本CPU）
	for (; i + 3 < _Count; i += 4)
	{
		__m128i va = _mm_loadu_si128(reinterpret_cast<const __m128i*>(A + i));
		__m128i vb = _mm_loadu_si128(reinterpret_cast<const __m128i*>(B + i));
		__m128i vsum = _mm_add_epi32(va, vb);
		_mm_storeu_si128(reinterpret_cast<__m128i*>(_Dst + i), vsum);
	}
	// 处理最后3个块
	for (; i < _Count; ++i) { _Dst[i] = A[i] + B[i]; }
}

mpz_int mpz_int::QuicknessAdd_SIMD(const mpz_int& mpz1, const mpz_int& mpz2)
{
	if (!mpz1._Valid || !mpz2._Valid) { return MPZ_INVALID; }
	//符号位相同
	if (mpz1._Positive == mpz2._Positive)
	{
		//做绝对值运算 返回相同符号位
		return mpz_int(DoQuicknessAdd_Unsigned_SIMD(mpz1._BigIntBlocks, mpz2._BigIntBlocks), mpz1._Positive);
	}
	//符号位不相同
	//如果考虑到符号位 则一定要对齐 否则补码运算就是错的!!!!!!
	mpz_int M1(mpz1), M2(mpz2);
	mpz_int::MpzAlign_Inplace(M1, M2);
	//比较绝对值
	int absCmpRes = DoCompare_Unsigned(M1._BigIntBlocks, M2._BigIntBlocks);
	//绝对值相同 符号相反直接返回0
	if (absCmpRes == 0) return mpz_int(0);

	//补码准备，正数不变 负数取补码
	BigIntBlocks M1ComBlocks;
	BigIntBlocks M2ComBlocks;
	BigIntBlocks finalBlockRes;
	int finalPositive = 0;
	if (M1._Positive < 0) { M1ComBlocks = DoQuickTwo_Complement(M1._BigIntBlocks); }
	else { M1ComBlocks = M1._BigIntBlocks; }
	if (M2._Positive < 0) { M2ComBlocks = DoQuickTwo_Complement(M2._BigIntBlocks); }
	else { M2ComBlocks = M2._BigIntBlocks; }
	//做补码相加
	finalBlockRes = DoQuicknessAdd_Unsigned_SIMD(M1ComBlocks, M2ComBlocks);

	//符号位取决于绝对值大的一方
	if (absCmpRes > 0) {
		finalPositive = M1._Positive;
		//M1绝对值大，且M1为负 则一定溢出
		if (M1._Positive < 0) { finalBlockRes = DoQuickTwo_Complement(finalBlockRes); }
	}
	else
	{
		finalPositive = M2._Positive;
		//M2绝对值大，且M2为负 则一定溢出
		if (M2._Positive < 0) { finalBlockRes = DoQuickTwo_Complement(finalBlockRes); }
	}
	//截断高位
	if (finalBlockRes.size() > M1._BigIntBlocks.size()) { finalBlockRes.erase(finalBlockRes.begin(), finalBlockRes.begin() + 1); }
	return mpz_int(finalBlockRes, finalPositive);
}

// 超大规模数据才能体现出SIMD的优势
// 带进位的大整数加法（SIMD加速）
BigIntBlocks mpz_int::DoQuicknessAdd_Unsigned_SIMD(const BigIntBlocks& A, const BigIntBlocks& B)
{
	//输入参数一定是合法的无多余前置0的,从拷贝构造就限制了!!! 而且此方法不对外提供

	//方法一、追求极致零额外拷贝 不对齐 零额外拷贝还是有必要的,假设原数据有几KB，拷贝就是一比很大的开销 拷贝的开销远大于计算比较开销
	size_t diffSize = 0;
	BigIntBlocks addRes;
	size_t maxSize = std::max(A.size(), B.size());
	addRes.reserve(maxSize + 2); // 多预留1块，避免后续扩容
	addRes.resize(maxSize + 1, 0); //始终预留一位进位块 后续会手动剔除
	//A块大 addRes首部先插入A的前diffSize块(前面的进位块跳过空着)
	if (A.size() > B.size())
	{
		diffSize = A.size() - B.size();
		//我对insert的理解有误,真正insert一定是会腾出空间原来的空间，插入所有的元素，即原来元素一定不会被覆盖掉，即size会变大
		//addRes.insert(addRes.begin() + 1, A.begin(), A.begin() + diffSize);
		// 零拷贝插入A的高diffSize块（这些块B没有，直接复用）
		std::copy(A.begin(), A.begin() + diffSize, addRes.begin() + 1);
		//SIMD加速无进位加法 ===> 即快速获得每个子块的低32位有效位
		AddNoCarry_AVX2(A.data() + diffSize, B.data(), addRes.data() + diffSize + 1, B.size());
	}
	//A块小等 addRes首部先插入B的前diffSize块(包含了diffSize == 0的情况)
	else
	{
		diffSize = B.size() - A.size();
		//addRes.insert(addRes.begin() + 1, B.begin(), B.begin() + diffSize);
		std::copy(B.begin(), B.begin() + diffSize, addRes.begin() + 1);
		//SIMD加速无进位加法 ===> 即快速获得每个子块的低32位有效位
		AddNoCarry_AVX2(A.data(), B.data() + diffSize, addRes.data() + diffSize + 1, A.size());
	}

	//处理进位（串行）
	// 逆序遍历 使用逆向迭代器是不会出错的  但是需要3个迭代器遍历  逆向索引有很多潜在问题
	//逆向遍历 想要遍历到0索引 判断条件必须是i>0 因为i>=0永远成立 无限循环

	//1、底层只做cmp比较 不重复计算子块和 即32位有效位
	//2、不需要用额外用到UINT32 carry 额外内存
	//3、直接把最高位的进位1 条件也考虑进去了

	//之前这里错了,不需要都遍历 只需遍历进行SIMD加法的块数 从右往前
	//用迭代器 不会出错 索引容易出错
	auto AItr = A.rbegin();
	auto BItr = B.rbegin();
	auto addResItr = addRes.rbegin();
	while (AItr != A.rend() && BItr != B.rend())
	{
		UINT32 x = *AItr, y = *BItr, _z = *addResItr;
		//当其中1个子块是0 肯定不传递进位
		//if (x == 0 || y == 0) { continue; }
		//当两个子块都不是0  且满足z<= min(x,y) 一定产生进位
		if (x != 0 && y != 0 && _z <= std::min(x, y)) { *(addResItr + 1) += 1; }
		//向前移动迭代器
		AItr++, BItr++, addResItr++;
	}
	//上面的情况 已经把额外的进位也判断掉了
	if (!addRes.empty() && addRes.front() == 0) { addRes.erase(addRes.begin(), addRes.begin() + 1); }

	TrimZero_Inplace(addRes);

	return addRes;

	/*
	//方法二、不追求极致的优化版本 使用对齐方式写起来方便不易出错 对齐之后的块数一定相等 避免手动去比较块大小导致的边界判断错误(但是多了拷贝的开销)
	//addRes 最多溢出一块
	BigIntBlocks addRes;
	addRes.resize(std::max(A.size(), B.size())+1,0);

	BigIntBlocks A1(A), B1(B);
	BigIntAlign_Replace(A1, B1);
	size_t bSize = A1.size();
	//SIMD加速无进位加法 ===> 即快速获得每个子块的低32位有效位
	AddNoCarry_AVX2(A1.data(), B1.data(), addRes.data(), bSize);
	//  处理进位（串行）
	// 逆序遍历 使用逆向迭代器是不会出错的  但是需要3个迭代器遍历  逆向索引有很多潜在问题
	//逆向遍历 想要遍历到0索引 判断条件必须是i>0 因为i>=0永远成立 无限循环
	//优点
	1、底层只做cmp比较 不重复计算子块和 即32位有效位
	2、不需要用额外用到UINT32 carry 额外内存
	3、直接把最高位的进位1 条件也考虑进去了

	for (size_t i = A1.size(); i > 0; i--)
	{
		UINT32 x = A1[i - 1], y = B1[i - 1], _z = addRes[i];
		//当其中1个子块是0 肯定不传递进位
		if (x == 0 || y == 0) { continue; }
		//当两个子块都不是0  修正后的z<= min(x,y) 必定进位
		if (_z <= std::min(A1[i - 1], B1[i - 1]))
		{
			//修正结果集前一位有效位 给它补上丢失的1 addRes一定不会越界的 addRes高位天生多1块 故addRes[i-1]天生就是需要跟新的索引位置
			addRes[i - 1] += 1;
		}
	}
	//上面的情况 已经把额外的进位也判断掉了
	if (addRes.front() == 0) { addRes.erase(addRes.begin(), addRes.begin() + 1); }
	return addRes;
	*/
}

//左移
void mpz_int::DoLeftShift_Unsigned_SIMD_Inplace(BigIntBlocks& B, size_t shift)
{
	//零移位
	if (shift == 0 || BigInt_EqualZero(B)) { return; }
	//块间移位
	size_t blockSizeShift = shift / 32;
	//块内移位
	int remainsShift = shift % 32;
	B.reserve(B.size() + blockSizeShift + 2);
	//块间移位 末尾添加块数
	B.insert(B.end(), blockSizeShift, 0);
	//!!!左移必须从最左往右遍历!!!
	if (remainsShift)
	{
		// 首部添加1个0 为了内部小移位 0-31位数
		B.insert(B.begin(), 1, 0);
		size_t bSize = B.size();
		size_t simdCount = bSize / 8;
		size_t begIdx = 0;
		UINT32* dataPtr = B.data();
		// 末尾添加一个0 为了SIMD移位对齐(这个数据不作为遍历数)
		B.insert(B.end(), 1, 0);
		for (size_t i = 0; i < simdCount; i++)
		{
			__m256i x = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dataPtr + begIdx));
			__m256i y = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dataPtr + begIdx + 1));
			__m256i z = _mm256_or_si256(_mm256_slli_epi32(x, remainsShift), _mm256_srli_epi32(y, 32 - remainsShift));
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(dataPtr + begIdx), z);
			begIdx += 8;
		}
		for (size_t i = begIdx; i < bSize; i++)
		{
			B[i] = (B[i] << remainsShift) | (B[i + 1] >> (32 - remainsShift));
		}
		//清空特意留的最后一块0
		B.pop_back();
	}
	// 去除前方无效0 如果全0 保留1个0
	TrimZero_Inplace(B);
}

//右移
void mpz_int::DoRightShift_Unsigned_SIMD_Inplace(BigIntBlocks& B, size_t shift)
{
	// 特殊情况：移位0位或数值为0，直接返回自身
	if (shift == 0 || BigInt_EqualZero(B)) { return; }
	// 超出右移位数 直接返回0
	if (shift >= B.size() * 32)
	{
		B = { 0 };
		return;
	}
	// 舍低位 高位不补0
	// 不改变原始数据
	// 块间移位
	size_t blockSizeShift = shift / 32;
	// 剩余块内移位
	int remainsShift = shift % 32;
	// 舍去末尾blockSizeShift个块
	B.erase(B.end() - blockSizeShift, B.end());
	//临时首部添加1个0 便于SIMD对齐
	B.insert(B.begin(), 1, 0);
	size_t bSize = B.size();
	size_t simdCount = (bSize - 1) / 8;
	UINT32* dataPtr = B.data();
	size_t begIdx = bSize - 1;
	//!!!右移必须从最右往左遍历!!!
	if (remainsShift)
	{
		for (size_t i = 0; i < simdCount; i++)
		{
			begIdx -= 8;
			__m256i x = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dataPtr + begIdx + 1));
			__m256i y = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(dataPtr + begIdx));
			__m256i z = _mm256_or_si256(_mm256_srli_epi32(x, remainsShift), _mm256_slli_epi32(y, 32 - remainsShift));
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(dataPtr + begIdx + 1), z);
		}
		for (size_t i = begIdx; i > 0; i--)
		{
			B[i] = (B[i] >> remainsShift) | (B[i - 1] << (32 - remainsShift));
		}
		//擦除临时填充的首部0
		B.erase(B.begin(), B.begin() + 1);
	}
	// 去除前方无效0 如果全0 保留1个0
	TrimZero_Inplace(B);
}

//输入与输出进制完全对应 10进制
MpzStrDivRes mpz_int::QuickDiv_SmallScale_Base10(const std::string& dividend, UINT32 divisor)
{
	//这个方法应该是有很多溢出问题 只作为思想联系 实际不太会考虑这个办法
	//但是这个方法求摸 很快
	//除数不能是0
	if (divisor == 0) {
		throw std::logic_error("Invalid divisor 0!");
	}
	if (divisor == UINT32_MAX) {
		throw std::runtime_error("Out of calculate capacity!");
	}

	//清空前侧多余的0 至少会保留1个'0'
	std::string fDividend = TrimZero_No_Replace(dividend, 10);

	//这里面不要求长度 只检查内容
	if (!CheckNumString(fDividend, 10)) {
		throw std::logic_error("Invalid input " + dividend);
	}

	//只剩下'0' 除以任何数 结果都是0
	if (fDividend[0] == '0') {
		return { "0","0" };
	}

	//构造商余结构体
	MpzStrDivRes finalRes;
	//最终的商
	std::string quotientRes;

	//中间处理结果 小整数
	UINT64 remainderProc = 0, quotientProc = 0;
	//value 每一次参与运算的值
	UINT64 value = 0;
	//分开写 代码量稍大点 但逻辑清晰点 万一错误也方便修改
	//16进制压缩 每两个字节遍历 或者直接转化为字节串数组操作 上面已经检查过合法性
	//涉及到计算全部用无符号数 否则会出问题 不涉及四则运算没有区别
	//10进制非压缩 逐个遍历
	for (char decNumChar : fDividend) {
		//前一位余数*权重 + 当前位数值
		value = asc_dec_single_u(decNumChar) + 10 * remainderProc;
		//传递余数 给下一位
		remainderProc = value % divisor;
		//跟新商
		quotientProc = value / divisor;
		//不是div!=0才追加，而是quotient非空 或 div!=0时追加（避免丢失前导0后的有效位）
		//通俗来讲就是商的高位在出现'1'之后 后面所有的'0'都需要拼接
		//当商的高位是'0' 拼接后面的'0'没有意义
		//即找到第一个商'1' 后面即自然都添加 否则会丢失后面所有的有效'0'
		if (quotientRes.empty() && quotientProc == 0) {
			continue;
		}
		//这里的商的每一位权重不会超过10
		quotientRes.push_back(hex_asc_single_u(static_cast<BYTE>(quotientProc)));
	}

	//跟新最终的结果
	// 处理商为空的情况 div全程为0
	finalRes.quotient = quotientRes.empty() ? "0" : quotientRes;
	finalRes.remainder = toString(remainderProc, 10);
	return finalRes;
}

//输入与输出进制完全对应 16进制
MpzStrDivRes mpz_int::QuickDiv_SmallScale_Base16(const std::string& dividend, UINT32 divisor)
{
	//这个方法应该是有很多溢出问题 作为算法思想练习
	//但是这个方法求摸 很快
	//除数不能是0
	if (divisor == 0) {
		throw std::logic_error("Invalid divisor 0!");
	}
	if (divisor == UINT32_MAX) {
		throw std::runtime_error("Out of calculate capacity!");
	}
	//清空前侧多余的'0' 至少会保留"00"
	std::string fDividend = TrimZero_No_Replace(dividend, 16);

	//这里面不要求长度 只检查内容
	if (!CheckNumString(fDividend, 16)) {
		throw std::logic_error("Invalid input " + dividend);
	}

	//只剩下'0' 除以任何数 结果都是0
	if (fDividend == "00") {
		return { "00","00" };
	}

	//手动构造偶数对齐 便于后面的压缩处理 因为不影响结果
	if (fDividend.size() % 2 == 1) {
		fDividend = '0' + fDividend;
	}

	//构造商余结构体
	MpzStrDivRes finalRes;
	//中间处理结果
	std::string quotientRes;
	UINT64 mod = 0, divMid = 0;
	//value 每一次参与运算的值
	UINT64 value = 0;
	//分开写 代码量稍大点 但逻辑清晰点 万一错误也方便修改
	//16进制压缩 每两个字节遍历 或者直接转化为字节串数组操作 上面已经检查过合法性
	//涉及到计算全部用无符号数 否则会出问题 不涉及四则运算没有区别
	size_t orderSize = fDividend.size() / 2;
	BYTE* orderHexs = new BYTE[orderSize + 1]{ 0 };
	ascs_hexs_cu(fDividend.c_str(), fDividend.size(), (char*)orderHexs);

	for (size_t orderIdx = 0; orderIdx < orderSize; orderIdx++) {
		//前一位余数*权重 + 当前位数值
		value = orderHexs[orderIdx] + 256 * mod;
		//传递余数 给下一位
		mod = value % divisor;
		//跟新商
		divMid = value / divisor;
		if (quotientRes.empty() && divMid == 0) {
			continue;
		}
		//这里的商的每一位权重不会超过16 两位不会超过FF 放心压缩
		//!!!这里这里要进行扩展转换 比如21即0x15 要变成"15" 否则就是错的！！！
		//hex_asc_single_u因为这个函数是非压缩转化
		BYTE highByte = static_cast<BYTE>(divMid) >> 4; //保留高4位
		BYTE lowByte = static_cast<BYTE>(divMid) & 0x0F; //保留低4位

		quotientRes.push_back(hex_asc_single_u(highByte));
		quotientRes.push_back(hex_asc_single_u(lowByte));
	}

	//跟新最终的结果
	//处理商为空的情况 div全程为0
	finalRes.quotient = quotientRes.empty() ? "00" : quotientRes;
	finalRes.remainder = toString(mod, 16); //toString会自动对齐2倍数的'0'

	//释放堆区
	delete[] orderHexs;

	return finalRes;
}
