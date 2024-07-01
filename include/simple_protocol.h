#ifndef __SAMPLE_PROTOCOL_H__
#define __SAMPLE_PROTOCOL_H__

#include <string>
#include <cstdint>
#include <vector>
#include <queue>
#include <algorithm>
#include <array>
#include <cstring>

#include "simple_protocol_impl.h"

/// @brief 简易协议类型
/// @note 简易协议类型，用于定义简易协议的类型，包括同步头、通道描述类型、长度描述类型等。
/// @note [SYNC_HEADER | FRAME_LEN | CHANNEL | DATA | CRC16]
/// @note FRAME_LEN是CHANNEL、DATA和CRC16的长度；
/// @note CRC16是包含了FRAME_LEN、CHANNEL和DATA三个部分的CRC16校验值。
class SimpleProtocol : public SimpleProtocolImpl
{
private:
    const std::vector<uint8_t> __sync_header;
    const uint32_t __sync_header_size{static_cast<uint32_t>(__sync_header.size())}; // 同步头长度
    const uint32_t __channel_size;                                                  // 同步通道长度
    const uint32_t __data_len_size;                                                 // 数据长度长度
    const uint32_t __frame_len_size{__data_len_size};                               // 帧长度长度
    const bool __en_crc;                                                            // 是否启用CRC校验
    const uint32_t __max_frame_len;                                                 // 最大帧长度
    const uint32_t __timeout_ms{0};                                                 // 接收超时时间，单位毫秒

    const uint32_t __header_size{static_cast<uint32_t>(__sync_header.size() + __data_len_size + __channel_size)}; // 包关长度
    const uint32_t __crc16_size{static_cast<uint32_t>(__en_crc ? 2 : 0)};                                         // 校验和长度

    std::vector<uint8_t> __recv_buffer; // 接收数据的缓存

    uint64_t __prev_update_time_stamp{0}; // 上一次更新时间戳
public:
    SimpleProtocol &push_back(const uint8_t *data, size_t size) override
    {
        if (__timeout_ms > 0)
        {
            __prev_update_time_stamp = curr_timestemp_ms();
        }

        __recv_buffer.insert(__recv_buffer.end(), data, data + size);
        return *this;
    }

    bool buffer_is_empty() const override
    {
        return __recv_buffer.size() == 0;
    };

    void buffer_flush() override
    {
        __recv_buffer.clear();
    }

    const frame_t parse() override
    {
        // 1 处理缓存无效条件
        // 1.1 检测是否为空缓存
        if (__recv_buffer.size() == 0)
        {
            return {FrameStatus::BUFFER_EMPTY, 0, {}};
        }

        // 1.2 检查是否超时
        if (__timeout_ms > 0)
        {
            if (__prev_update_time_stamp + __timeout_ms < curr_timestemp_ms())
            {
                frame_t ret{FrameStatus::BUFFER_TIMEOUT, 0, std::vector<uint8_t>{__recv_buffer.begin(), __recv_buffer.end()}};
                __recv_buffer.clear();
                return ret;
            }
        }

        // 1.3 如果数据的长度太短，不能立刻处理
        if (__recv_buffer.size() < __header_size + __crc16_size)
        {
            return {FrameStatus::BUFFER_NOT_ENOUGH, 0, {}};
        }

        // 2 查找同步头
        auto start_it = std::search(__recv_buffer.begin(), __recv_buffer.end(), __sync_header.begin(), __sync_header.end());
        // 2.1 删除无同步头时的缓存
        if (start_it == __recv_buffer.end()) // 没找到同步头，清空缓存
        {
            frame_t ret{FrameStatus::BUFFER_INVALID, 0, std::vector<uint8_t>{__recv_buffer.begin(), __recv_buffer.end()}};
            __recv_buffer.clear();
            return ret;
        }

        // 2.2 移除同步头前面的任何数据
        size_t start = std::distance(__recv_buffer.begin(), start_it);
        if (start > 0)
        {
            frame_t ret{FrameStatus::BUFFER_BROKEN, 0, std::vector<uint8_t>{__recv_buffer.begin(), __recv_buffer.begin() + start}};
            __recv_buffer.erase(__recv_buffer.begin(), start_it);
            return ret;
        }

        // 3 检查数据长度是否足够读取长度信息，以进行下步的处理
        // 3.1 解析长度
        uint32_t length{0}; // 包体长度，CHANNEL、DATA和CRC16的长度
        memcpy(&length, &__recv_buffer[__sync_header_size], __frame_len_size);

        // 3.2 检查长度是否足够，如果不够长，返回，等待下次处理
        if (__recv_buffer.size() < __sync_header_size + __data_len_size + length)
        {
            return {FrameStatus::LENGTH_NOT_ENOUGH, 0, {}};
        }

        // 3.3 处理长度异常（如果超出理论最大值）
        if (length > (__max_frame_len - (__sync_header_size + __data_len_size)))
        {
            return {FrameStatus::LENGTH_ERROR, 0, __reinit_recv_buffer_header()};
        }

        // 4 提取数据
        // 4.1 解析通道
        uint32_t channel{0};
        memcpy(&channel, &__recv_buffer[__sync_header_size + __frame_len_size], __channel_size);

        // 4.2 解析数据
        auto data_len = length - __channel_size - __crc16_size;
        std::vector<uint8_t> frame_data{
            __recv_buffer.begin() + __sync_header_size + __frame_len_size + __channel_size,
            __recv_buffer.begin() + __sync_header_size + __frame_len_size + __channel_size + data_len};

        // 5 计算CRC
        if (__en_crc)
        {
            uint16_t crc{crc16(&__recv_buffer[__sync_header_size], __frame_len_size + __channel_size + data_len)};
            uint16_t received_crc{0};
            memcpy(&received_crc, &__recv_buffer[__sync_header_size + __frame_len_size + __channel_size + data_len], __crc16_size);
            if (crc != received_crc) // 检查CRC
            {
                return {FrameStatus::CRC_ERROR, 0, __reinit_recv_buffer_header()};
            }
        }

        // 6 数据有效，从缓冲区移除已解析的数据
        __recv_buffer.erase(__recv_buffer.begin(), __recv_buffer.begin() + __sync_header_size + __frame_len_size + length);

        return {FrameStatus::VALID, channel, frame_data};
    }

    const std::vector<uint8_t> pack(const void *data, const size_t data_len, const uint32_t channel = 1) override
    {
        std::vector<uint8_t> ret;
        ret.reserve(__sync_header_size + __frame_len_size + __channel_size + data_len + __crc16_size);
        // 1 添加同步头
        ret.insert(ret.end(), __sync_header.begin(), __sync_header.end());
        // 2 添加长度信息
        uint32_t length{static_cast<uint32_t>(data_len + __channel_size + __crc16_size)};
        ret.insert(ret.end(), (uint8_t *)&length, (uint8_t *)&length + __frame_len_size);
        // 3 添加通道信息
        ret.insert(ret.end(), (uint8_t *)&channel, (uint8_t *)&channel + __channel_size);
        // 4 添加数据
        ret.insert(ret.end(), (uint8_t *)data, (uint8_t *)data + data_len);
        // 5 添加CRC
        if (__en_crc)
        {
            auto crc{crc16(ret.begin() + __sync_header_size, ret.end())};
            ret.insert(ret.end(), (uint8_t *)&crc, (uint8_t *)&crc + __crc16_size);
        }
        return ret;
    }

    SimpleProtocol() = delete;

    /// @brief 构造函数
    /// @param sync_header 同步头
    /// @param data_len_size 长度描述类型，最大长度为4字节
    /// @param channel_size 通道描述类型，最大长度为2字节
    /// @param en_crc 是否启用CRC校验，如果开启，将对 “FRAME_LEN | CHANNEL | DATA ”数据进行校验
    /// @param max_frame_len 最大包长度，包容长度“[SYNC_HEADER | FRAME_LEN | CHANNEL | DATA | CRC16]”
    SimpleProtocol(std::vector<uint8_t> sync_header = {0xAA, 0xAB},
                   const uint8_t data_len_size = 1,
                   const uint8_t channel_size = 1,
                   const bool en_crc = true,
                   const uint32_t max_frame_len = 256,
                   const uint32_t timeout_ms = 1000)
        : __sync_header(std::move(sync_header)),
          __data_len_size(data_len_size > 4 ? 4 : data_len_size),
          __channel_size(channel_size > 2 ? 2 : channel_size),
          __en_crc(en_crc),
          __max_frame_len(max_frame_len),
          __timeout_ms(timeout_ms)
    {
        __recv_buffer.reserve(max_frame_len * 2);
    }

    virtual ~SimpleProtocol()
    {
    }

private:
    /// @brief 重新初始化缓存，将缓存中已解析的数据移除
    /// @return 返回一个帧数据，包含状态和数据
    /// @note 在进行此操作时，需要保证数据的同步头在缓存的最前面
    std::vector<uint8_t> __reinit_recv_buffer_header()
    {
        std::vector<uint8_t> ret{};
        auto start_it = std::search(__recv_buffer.begin() + 2, __recv_buffer.end(), __sync_header.begin(), __sync_header.end()); // 跳过最前面的同步头搜索
        if (start_it == __recv_buffer.end())                                                                                     // 没找到新的同步头，清空缓存
        {
            ret.insert(ret.end(), __recv_buffer.begin(), __recv_buffer.end());
            __recv_buffer.clear();
        }
        else
        {
            ret.insert(ret.end(), __recv_buffer.begin(), start_it);
            __recv_buffer.erase(__recv_buffer.begin(), start_it);
        }
        return ret;
    }
};

#endif // __SAMPLE_PROTOCOL_H__
