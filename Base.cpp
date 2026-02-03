#include"Base.h"

static int Base64_Encode(const BYTE* src, int srcSize, BYTE* dst, int* dstSize)
{
	int minReqSize = (srcSize + 3 - 1) / 3 * 4;
	if (*dstSize < minReqSize) {
		return 2;
	}
	memset(dst, 0, minReqSize);
	//固定映射表
	const char mMap[65] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	//完整3B的块数
	int blockSize = srcSize / 3;
	//余块数
	int rbSize = srcSize % 3;
	//统计最终的结果
	int retCount = 0;
	//扩展 编码
	//3B一组处理 每6bit映射成1个可见字符
	for (int i = 0; i < blockSize; i++) {
		int begIdx = i * 3;
		//封装法
		//索引0 高6位
		BYTE b0 = GetHighBit(src[begIdx], 6);
		//索引0 低2位 拼接 索引1 高4位
		BYTE b1 = BitJoint(src[begIdx], 2, src[begIdx + 1], 4);
		//索引1 低4位 拼接 索引2 高2位
		BYTE b2 = BitJoint(src[begIdx + 1], 4, src[begIdx + 2], 2);
		//索引2 低6位
		BYTE b3 = GetLowBit(src[begIdx + 2], 6);
		//映射成可见字符
		dst[retCount++] = mMap[b0];
		dst[retCount++] = mMap[b1];
		dst[retCount++] = mMap[b2];
		dst[retCount++] = mMap[b3];
	}
	//处理余块
	//余1块 需填充两个'='
	if (rbSize == 1) {
		//索引-1 高6位
		BYTE b0 = GetHighBit(src[srcSize - 1], 6);
		//索引-1 低2位 拼接4个'0'
		BYTE b1 = BitJoint(src[srcSize - 1], 2, 0, 4);
		dst[retCount++] = mMap[b0];
		dst[retCount++] = mMap[b1];
		dst[retCount++] = '=';
		dst[retCount++] = '=';
	}
	//余2块 需填充一个'='
	else if (rbSize == 2) {
		//索引-2 高6位
		BYTE b0 = GetHighBit(src[srcSize - 1], 6);
		//索引-2 低2位 拼接 索引-1 高4位
		BYTE b1 = BitJoint(src[srcSize - 2], 2, src[srcSize - 1], 4);
		//索引-1 低4位 拼接 2个'0'
		BYTE b2 = BitJoint(src[srcSize - 1], 4, 0, 2);
		dst[retCount++] = mMap[b0];
		dst[retCount++] = mMap[b1];
		dst[retCount++] = mMap[b2];
		dst[retCount++] = '=';
	}
	//跟新实际输出长度
	*dstSize = retCount;
	return 0;
}

static BYTE Base64_Encoded_Convert(BYTE c) {

	if (c >= 'A' && c <= 'Z') {
		return c - 'A';
	}
	else if (c >= 'a' && c <= 'z') {
		return c - 'a' + 26;
	}
	else if (c >= '0' && c <= '9') {
		return c - '0' + 52;
	}
	else if (c == '+') {
		return 62;
	}
	else if (c == '/') {
		return 63;
	}
	//其它非法字符
	else {
		return 0xFF;
	}
}

static int Base64_Decode(const BYTE* src, int srcSize, BYTE* dst, int* dstSize)
{
	if (srcSize == 0 || srcSize % 4 != 0) {
		return 2;
	}
	int minReqSize = srcSize / 4 * 3;
	if (*dstSize < minReqSize) {
		return 2;
	}
	memset(dst, 0, minReqSize);
	int endIdx = srcSize - 1;
	int blockSize = srcSize / 4;
	int retCount = 0;
	int padCount = 0;

	//统计末尾的填充'='数量
	while (endIdx && src[endIdx] == '=') {
		padCount++;
		endIdx--;
		if (padCount == 3) {
			return 3;
		}
	}

	BYTE bGroup[4] = { 0 };
	int validSize = 0;
	//遍历 压缩 (暂时默认输入都是合法的)
	for (int i = 0; i < blockSize; i++) {
		//默认初始有效长度4B
		validSize = 4;
		//最后一块 特殊处理
		if (i == blockSize - 1) {
			//填充1个'=' ===>原来余2块
			if (padCount == 1) {
				validSize = 3;
			}
			//填充2个'=' ===>原来余1块
			else if (padCount == 2) {
				validSize = 2;
			}
		}
		int begIdx = i * 4;
		//映射成原始数据
		for (int k = 0; k < validSize; k++) {
			bGroup[k] = Base64_Encoded_Convert(src[begIdx + k]);
			if (bGroup[k] == 0xFF) {
				return 4;
			}
		}
		//将8bit 压缩成 6bit
		//压缩 32bit 成24bit

		//索引0 低6位 拼接 索引1 有效高2位
		dst[retCount++] = (bGroup[0] << 2) | (bGroup[1] >> 4);
		if (validSize >= 3) {
			//索引1 低4位 拼接 索引2 有效高4位
			dst[retCount++] = (bGroup[1] << 4) | (bGroup[2] >> 2);
		}
		if (validSize == 4) {
			//索引2 低2位 拼接 索引3低6位
			dst[retCount++] = (bGroup[2] << 6) | (bGroup[3]);
		}
	}
	*dstSize = retCount;
	return 0;
}

int Base64(BYTE type, const BYTE* src, int srcSize, BYTE* dst, int* dstSize)
{
	if (!src || !dst || !dstSize) {
		return 1;
	}
	if (type == 0x00) {
		return Base64_Encode(src, srcSize, dst, dstSize);
	}
	else if (type == 0x01) {
		return Base64_Decode(src, srcSize, dst, dstSize);
	}
	else {
		return 2;
	}
}
