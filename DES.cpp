#include"DES.h"

static void Global_Permutation(const BYTE* src, int srcBitSize, BYTE* dst, int dstBitSize, const BYTE* table)
{
	if (!src || !dst || !table) {
		return;
	}
	memset(dst, 0, dstBitSize / 8);
	for (int i = 0; i < dstBitSize; i++) {
		BYTE oldIndex = table[i] - 1;
		BYTE newIndex = i;
		BYTE oldRow = oldIndex / 8;
		BYTE newRow = newIndex / 8;
		BYTE oldCol = oldIndex % 8;
		BYTE newCol = newIndex % 8;
		BYTE oldBit = (src[oldRow] >> (7 - oldCol)) & 0x01;
		BYTE newMask = (BYTE)0x01 << (7 - newCol);
		//清空所占比特位
		dst[newRow] &= ~newMask;
		if (oldBit == 1) {
			dst[newRow] |= newMask;
		}
	}
}

static void Global_Permutation_Wrap(const BYTE* src, int srcBitSize, BYTE* dst, int dstBitSize, const BYTE* table)
{
	memset(dst, 0, dstBitSize / 8);
	//bit转BYTE存储
	BYTE* srcByte = new BYTE[srcBitSize]{ 0 };
	BYTE* dstByte = new BYTE[dstBitSize]{ 0 };
	//用B存储每一个Bit
	for (int index = 0; index < srcBitSize; index++)
	{
		srcByte[index] = (src[index / 8] >> (7 - index % 8)) & 0x01;
	}
	//遍历置换表 跟新到decBYTE中
	for (int index = 0; index < dstBitSize; index++)
	{
		//index为新索引 table[index]-1为旧索引
		dstByte[index] = srcByte[table[index] - 1];
	}
	//Bit转回BYTE
	for (int i = 0; i < dstBitSize; i++) {
		dst[i / 8] |= (dstByte[i] << (7 - i % 8));
	}
	delete[]srcByte;
	delete[]dstByte;
}

static BYTE GetBit(const BYTE* A, BYTE index)
{
	//获取bit位值 只保留那1bit 其余清0
	return (A[index / 8] >> (7 - index % 8)) & 0x01;
}

static void swapBit(BYTE* A, BYTE index1, BYTE index2)
{
	if (!A) {
		return;
	}
	//所在行索引
	BYTE row1 = index1 / 8;
	BYTE row2 = index2 / 8;
	//所在列索引
	BYTE col1 = index1 % 8;
	BYTE col2 = index2 % 8;
	//获取bit位值 只保留那1bit 其余清0
	BYTE b1 = (A[row1] >> (7 - col1)) & 0x01;
	BYTE b2 = (A[row2] >> (7 - col2)) & 0x01;
	//bit位相同 不用交换
	//bit位不相同,原bit逆变换
	if (b1 != b2) {
		//构造Mask
		BYTE mask1 = (BYTE)0x01 << (7 - col1);
		BYTE mask2 = (BYTE)0x01 << (7 - col2);
		A[row1] ^= mask1;
		A[row2] ^= mask2;
	}
}

//操作纯bit 难度太大 而且很难排查错误
static void DES_RingShiftLeft(BYTE* A, int n)
{
	if (!A) {
		return;
	}
	//只考虑DES循环左移1位,2位

	//前28位左移
	//记录左侧最高溢出
	BYTE leftoverflow = A[0] >> (8 - n);
	//处理前24位
	for (int i = 0; i < 3; i++) {
		//前位结果正确
		A[i] <<= n;
		//后位为下一个索引溢出值
		A[i] |= A[i + 1] >> (8 - n);
	}
	//处理25~28位
	//前位左移位 
	//中间位填充overflow
	//后位不变
	BYTE left4 = A[3] & 0xF0;
	BYTE right4 = A[3] & 0x0F;
	A[3] = (left4 << n) | (leftoverflow << 4) | right4;

	//后28位左移
	//记录右侧最高溢出
	BYTE rightoverflow = right4 >> (4 - n);
	//处理29~32位
	//前位不变
	//中间位左移
	//后位填充下一索引最高位
	left4 = A[3] & 0xF0; //这里left4需要跟新 right4不用跟新
	A[3] = left4 | (right4 << n) | (A[4] >> (8 - n));
	//处理后24位
	for (int i = 4; i < 7; i++) {
		A[i] <<= n;
		if (i == 6) {
			A[i] |= rightoverflow;
		}
		else {
			A[i] |= A[i + 1] >> (8 - n);
		}
	}
}

//bit转Byte操作 提高正确性
static void DES_RingShiftLeft_Wrap(const BYTE* src, BYTE* dst, int n)
{
	//空指针判断
	if (!src || !dst) {
		return;
	}
	//初始化
	memset(dst, 0, 7);
	// 将56位数据转换为位数组便于操作
	BYTE srcByte[56] = { 0 };
	for (int i = 0; i < 56; i++) {
		srcByte[i] = (src[i / 8] >> (7 - i % 8)) & 0x01;
	}

	// 对前28位(C部分)进行循环左移
	for (int shift = 0; shift < n; shift++) {
		// 保存第一位(C部分第一位)
		BYTE overflow = srcByte[0];
		// 移动前27位
		for (int i = 0; i < 27; i++) {
			srcByte[i] = srcByte[i + 1];
		}
		// 最后一位变为原来的第一位
		srcByte[27] = overflow;
	}

	// 对后28位(D部分)进行循环左移
	for (int shift = 0; shift < n; shift++) {
		// 保存第29位（D部分的第一位）
		BYTE overflow = srcByte[28];
		for (int i = 28; i < 55; i++) { // 移动D部分的前27位
			srcByte[i] = srcByte[i + 1];
		}
		srcByte[55] = overflow; // 最后一位变为原来的第29位
	}
	// 将位数组转换回字节数组
	for (int i = 0; i < 56; i++) {
		dst[i / 8] |= (srcByte[i] << (7 - i % 8));
	}
}

static void DES_SBOX_Permutation(const BYTE* src, BYTE* dst)
{
	if (!src || !dst) {
		return;
	}
	//一定要初始化
	memset(dst, 0, 4);
	//使用8个S盒
	BYTE index = 0;
	for (int i = 0; i < 8; i++) {
		//使用暴力解法
		//每6bit数据作为一组
		BYTE b[6] = { 0 };
		for (int k = 0; k < 6; k++) {
			b[k] = GetBit(src, index++);
		}
		//拼凑头尾作为row
		BYTE row = (b[0] << 1) | b[5];
		//拼凑中间4位作为col
		BYTE col = (b[1] << 3) | (b[2] << 2) | (b[3] << 1) | b[4];
		BYTE dstIdx = i / 2;
		BYTE sRet = SBox_Table[i][row][col] & 0x0f;
		//注释的做法不标准
		//奇数盒结果
		if (i % 2 == 1) {
			dst[dstIdx] |= sRet;
			//dec[decIdx] = (dec[decIdx] << 4) | sRet;
		}
		//偶数盒结果
		else {
			dst[dstIdx] |= (sRet << 4);
			//dec[decIdx] = sRet;
		}
	}
}

static void DES_SBOX_Permutation_Wrap(const BYTE* src, BYTE* dst)
{

	if (!src || !dst) {
		return;
	}
	//一定要初始化
	memset(dst, 0, 4);
	//Bit转BYTE暂存
	BYTE srcByte[48] = { 0 };
	for (int index = 0; index < 48; index++) {
		srcByte[index] = (src[index / 8] >> (7 - index % 8)) & 0x01;
	}

	//遍历src 每6个为一组
	for (int i = 0; i < 48; i += 6) {
		//首尾2bit拼接作为row 中间4bit作为col
		BYTE row = (srcByte[i] << 1) | srcByte[i + 5];
		BYTE col = (srcByte[i + 1] << 3) | (srcByte[i + 2] << 2) | (srcByte[i + 3] << 1) | (srcByte[i + 4]);
		//从S盒中映射作为高低位结果
		BYTE boxIndex = i / 6;
		BYTE retIndex = boxIndex / 2;
		BYTE boxRet = SBox_Table[boxIndex][row][col] & 0x0f;
		//这个做法更标准一点
		//奇数盒结果 存低4位
		if (boxIndex % 2 == 1) {
			dst[retIndex] |= boxRet;
		}
		//偶数盒结果 存高4位
		else {
			dst[retIndex] |= (boxRet << 4);
		}
	}
}

static void DES_Per(BYTE type, const BYTE* src, const BYTE* mKey, const BYTE* preIV, BYTE* dst)
{
	//中间参数准备
	//原始数据副本
	BYTE bufSrc[8] = { 0 };
	//IP置换暂存
	BYTE bufIP[8] = { 0 };
	//56位有效密钥
	BYTE validKey[7] = { 0 };
	// 存储16个子密钥（K1-K16，每个子密钥6字节=48位）
	BYTE childKeys[16][6] = { 0 };
	//Lx 32位
	BYTE bufLeft[4] = { 0 };
	//Rx 32位
	BYTE bufRight[4] = { 0 };
	//Shift暂存 56位
	BYTE bufShift[7] = { 0 };
	//RxE 48位
	BYTE bufRightEx[6] = { 0 };
	//S盒暂存 32位
	BYTE bufSBox[4] = { 0 };
	//P盒暂存 32位
	BYTE bufPBox[4] = { 0 };
	//轮迭代结果
	BYTE bufItr[8] = { 0 };

	//提取有效密钥
	//64位mKey进行 PC1置换 输出56位 validKey
	Global_Permutation_Wrap(mKey, 64, validKey, 56, PC_One_Table);
	//2.生成16把子密钥
	for (int i = 1; i <= 16; i++) {
		//循环左移
		//第1,2,9,16 循环左移1位
		if (i == 1 || i == 2 || i == 9 || i == 16) {
			DES_RingShiftLeft_Wrap(validKey, bufShift, 1);
		}
		//其余循环左移2位
		else {
			DES_RingShiftLeft_Wrap(validKey, bufShift, 2);
		}
		//将移位后的结果bufShift复制回validKey，供下一轮使用
		memcpy(validKey, bufShift, 7);
		//置换选择2 输出48位Kx  重复下一轮的迭代
		Global_Permutation_Wrap(bufShift, 56, childKeys[i - 1], 48, PC_Two_Table);
	}

	//3.备份处理
	memcpy(bufSrc, src, 8);
	//初始化
	memset(dst, 0, 8);

	//4.加密解密
	//加密16轮迭代正向使用密钥
	if (type == 0x00) {
		//加密前需要先 plain xor preIV
		//如果是ECB模式,iv会被填充为8B的0
		Bytes_Xor(bufSrc, preIV, bufSrc, 8);
		//IP置换
		Global_Permutation_Wrap(bufSrc, 64, bufIP, 64, IP_Table);
		//初始化Lx Rx 分别为IP置换结果前后32位
		memcpy(bufLeft, bufIP, 4);
		memcpy(bufRight, bufIP + 4, 4);
		for (int i = 1; i <= 16; i++) {
			//暂存右侧Rx-1
			BYTE temp[4] = { 0 };
			memcpy(temp, bufRight, 4);
			//x 从 1-16
			//Rx = Lx-1 xor F(Rx-1,Kx-1)
			//Lx = Rx-1  
			//R扩展 32位扩展输出48位
			Global_Permutation_Wrap(bufRight, 32, bufRightEx, 48, RxE_Table);
			Bytes_Xor(bufRightEx, childKeys[i - 1], bufRightEx, 6);

			//S盒代换输出32位
			DES_SBOX_Permutation_Wrap(bufRightEx, bufSBox);
			//P盒置换输出32位
			Global_Permutation_Wrap(bufSBox, 32, bufPBox, 32, PBox_Table);

			Bytes_Xor(bufLeft, bufPBox, bufRight, 4);

			//跟新Lx,Rx
			//Lx = Rx-1
			memcpy(bufLeft, temp, 4);
		}
	}
	//解密16轮迭代逆向使用密钥
	else {
		//IP置换
		Global_Permutation_Wrap(bufSrc, 64, bufIP, 64, IP_Table);
		//初始化Lx Rx 分别为IP置换结果前后32位
		memcpy(bufLeft, bufIP, 4);
		memcpy(bufRight, bufIP + 4, 4);
		for (int i = 16; i >= 1; i--) {
			BYTE temp[4] = { 0 };
			memcpy(temp, bufRight, 4);

			Global_Permutation_Wrap(bufRight, 32, bufRightEx, 48, RxE_Table);

			for (int k = 0; k < 6; k++) {
				bufRightEx[k] ^= childKeys[i - 1][k];
			}

			DES_SBOX_Permutation_Wrap(bufRightEx, bufSBox);
			Global_Permutation_Wrap(bufSBox, 32, bufPBox, 32, PBox_Table);

			Bytes_Xor(bufPBox, bufLeft, bufRight, 4);
			memcpy(bufLeft, temp, 4);
		}
	}
	//5.迭代结束后左右交换
	memcpy(bufItr, bufRight, 4);
	memcpy(bufItr + 4, bufLeft, 4);
	//6.IPV逆置换
	Global_Permutation_Wrap(bufItr, 64, dst, 64, IP_INV_Table);
	//7.解密后需要 plain xor preIV
	if (type == 0x01) {
		Bytes_Xor(dst, preIV, dst, 8);
	}
}

static int Triple_DES_Per(BYTE type, const BYTE* src, const BYTE* mKey, int mKeySize, const BYTE* preIV, BYTE* dst)
{
	//单密钥长度
	if (mKeySize == 8) {
		DES_Per(type, src, mKey, preIV, dst);
		return 0;
	}
	BYTE paddedKey[24] = { 0 };
	BYTE bufMid0[8] = { 0 };
	BYTE bufMid1[8] = { 0 };
	//双倍密钥长度
	if (mKeySize == 16) {
		//密钥扩充
		memcpy(paddedKey, mKey, 16);
		memcpy(paddedKey + 16, mKey, 8);
	}
	//三倍密钥长度
	else {
		memcpy(paddedKey, mKey, 24);
	}

	//整个一块加密解密 用一个iv
	//完整加密 
	if (type == 0x00) {
		//用k1加密
		DES_Per(0x00, src, paddedKey, preIV, bufMid0);
		//用k2解密
		DES_Per(0x01, bufMid0, paddedKey + 8, preIV, bufMid1);
		//用k3加密
		DES_Per(0x00, bufMid1, paddedKey + 16, preIV, dst);
	}
	//完整解密
	else {
		//用k3解密
		DES_Per(0x01, src, paddedKey + 16, preIV, bufMid0);
		//用k2加密
		DES_Per(0x00, bufMid0, paddedKey + 8, preIV, bufMid1);
		//用k1解密
		DES_Per(0x01, bufMid1, paddedKey, preIV, dst);
	}
	return 0;
}

//对外提供的通用方法
int Triple_DES_Byte(BYTE type, const BYTE* src, int srcSize, const BYTE* mKey, int mKeySize, const BYTE* iv, BYTE* dst) {
	//空指针
	if (!src || !mKey || !dst) {
		return 1;
	}
	//操作类型
	if (type != 0x00 && type != 0x01) {
		return 2;
	}
	//密钥长度
	if (mKeySize != 8 && mKeySize != 16 && mKeySize != 24) {
		return 3;
	}
	//输入长度
	if (srcSize <= 0 || srcSize % 8 != 0) {
		return 4;
	}
	//iv为NULL ECB 否则CBC模式
	BYTE preIV[8] = { 0 };
	if (iv) {
		memcpy(preIV, iv, 8);
	}
	//8块为1组
	for (int i = 0; i < srcSize; i += 8) {
		//加密 加密后的密文作为下一组的输入iv
		if (type == 0x00) {
			Triple_DES_Per(type, src + i, mKey, mKeySize, preIV, dst + i);
			//跟新iv
			memcpy(preIV, dst + i, 8);
		}
		//解密 解密前的密文作为下一组的输入iv
		else {
			Triple_DES_Per(type, src + i, mKey, mKeySize, preIV, dst + i);
			memcpy(preIV, src + i, 8);
		}
	}
	return 0;
}

int Triple_DES_Str(BYTE type, const char* src, const char* mKey, const char* iv, char* dst)
{
	if (!src || !mKey || !iv || !dst) {
		return 1;
	}
	return 0;
}

