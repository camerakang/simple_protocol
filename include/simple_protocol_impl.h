#ifndef __SIMPLE_PROTOCOL_IMPL_H__
#define __SIMPLE_PROTOCOL_IMPL_H__

#include <cstdint>
#include <vector>
#include <type_traits>
#include <string>
#include <chrono>

class SimpleProtocolImpl
{
public:
    /// @brief 数据包状态
    enum class FrameStatus
    {
        BUFFER_EMPTY = 0,      // 缓冲区为空
        BUFFER_INVALID = 1,    // 无效缓冲区，没有可以使用的数据
        BUFFER_TIMEOUT = 2,    // 缓冲区超时，连续一定时间没有接收到数据，但在缓存中有数据
        BUFFER_BROKEN = 3,     // 一帧数据开关前面有未知意义的缓存
        BUFFER_NOT_ENOUGH = 4, // 缓冲区长度不足
        LENGTH_NOT_ENOUGH = 5, // 帧长度不足
        LENGTH_ERROR = 6,      // 帧长度错误
        CRC_ERROR = 7,         // 帧CRC错误
        INVALID = 8,           // 帧无效
        VALID = 9,             // 帧有效
    };

    /// @brief 解析出来的一帧数据
    struct frame_t
    {
        FrameStatus status;        // 当前帧的状态
        std::uint32_t channel;     // 通道号
        std::vector<uint8_t> data; // 帧数据

        /// @brief 将当前的帧数据转换为字符串
        /// @return 返回当前帧数据转换为字符串
        const std::string str_data()
        {
            return std::string{data.begin(), data.end()};
        }

        frame_t(FrameStatus status, std::uint32_t channel, std::vector<uint8_t> data) : status(status), channel(channel), data(std::move(data))
        {
        }
    };

public:
    /// @brief 将接收到的数据写入到缓存中
    /// @param data 接收到的数据
    /// @return 返回自身引用
    SimpleProtocolImpl &push_back(const std::vector<uint8_t> &data)
    {
        return push_back(data.data(), data.size());
    }

    /// @brief 将接收到的数据写入到缓存中
    /// @param data 接收到的数据
    /// @param size 数据大小
    /// @return 返回自身引用
    virtual SimpleProtocolImpl &push_back(const uint8_t *data, size_t size) = 0;

    /// @brief 解析数据包
    /// @return 返回解析结果
    virtual const frame_t parse() = 0;

    /// @brief 解析数据包
    /// @param data 接收到的数据
    /// @return 返回解析结果
    virtual const frame_t parse(const std::vector<uint8_t> &data)
    {
        if (!data.empty())
        {
            push_back(data);
        }
        return parse();
    }

    /// @brief 生成一个数据包
    /// @param data 需要打包的数据
    /// @param data_len 数据长度
    /// @param channel 通道号
    /// @return 打包后的数据
    /// @note 打包后的数据包含：同步头、长度信息、通道信息、数据、CRC16
    virtual const std::vector<uint8_t> pack(const void *data, const size_t data_len, const uint32_t channel) = 0;

    /// @brief 判断当前缓存是否为空
    /// @return 返回当前缓存是否为空
    virtual bool buffer_is_empty() const { return false; }

    /// @brief 清空缓存区域
    virtual void buffer_flush() {};

    const std::vector<uint8_t> pack(const std::vector<uint8_t> &data, const uint32_t channel = 1)
    {
        return pack(data.data(), data.size(), channel);
    }

    const std::vector<uint8_t> pack(const std::string &data, const uint32_t channel = 1)
    {
        return pack((void *)data.data(), data.size(), channel);
    }

    const std::vector<uint8_t> pack(const uint32_t channel, const void *data, const size_t data_len)
    {
        return pack(data, data_len, channel);
    }

    const std::vector<uint8_t> pack(const uint32_t channel, const std::vector<uint8_t> &data)
    {
        return pack(channel, data.data(), data.size());
    }

    const std::vector<uint8_t> pack(const uint32_t channel, const std::string &data)
    {
        return pack(channel, data);
    }

    /// @brief 获取当时时间戳
    /// @return 当前时间戳，单位毫秒
    virtual const uint64_t curr_timestemp_ms()
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    }

    SimpleProtocolImpl() = default;

    virtual ~SimpleProtocolImpl() = default;

    static uint16_t crc16(const void *buffer, size_t buffer_length)
    {
        uint8_t crc_hi = 0xFF; // 高位CRC byte 初始化
        uint8_t crc_lo = 0xFF; // 低位CRC byte 初始化
        unsigned int i;

        uint8_t *ucbuf = (uint8_t *)buffer;

        while (buffer_length--)
        {
            i = crc_hi ^ *ucbuf++; // 计算CRC
            crc_hi = crc_lo ^ __table_crc_hi[i];
            crc_lo = __table_crc_lo[i];
        }

        return (crc_hi << 8 | crc_lo);
    }

    static uint16_t crc16(const std::vector<uint8_t> &data)
    {
        return crc16(data.data(), data.size());
    }

#if __cplusplus >= 201703L
    // 辅助函数模板，用于检查是否存在某个成员函数
    template <typename T, typename = void>
    struct has_dereference : std::false_type
    {
    };

    template <typename T>
    struct has_dereference<T, std::void_t<decltype(std::declval<T &>().operator*())>> : std::true_type
    {
    };

    template <typename T, typename = void>
    struct has_increment : std::false_type
    {
    };

    template <typename T>
    struct has_increment<T, std::void_t<decltype(std::declval<T &>().operator++())>> : std::true_type
    {
    };

    template <typename T, typename = void>
    struct has_decrement : std::false_type
    {
    };

    template <typename T>
    struct has_decrement<T, std::void_t<decltype(std::declval<T &>().operator--())>> : std::true_type
    {
    };

    // 判断是否为有序迭代器
    template <typename T>
    struct is_bidirectional_iterator
        : std::conjunction<has_dereference<T>, has_increment<T>, has_decrement<T>>
    {
    };

    template <typename _IT_TYPE,
              typename = std::enable_if<is_bidirectional_iterator<_IT_TYPE>::value>>
    static uint16_t crc16(const _IT_TYPE &begin, const _IT_TYPE &end)
    {
        return crc16(&*begin, end - begin);
    }
#else
    static uint16_t crc16(const std::vector<uint8_t>::iterator &begin, const std::vector<uint8_t>::iterator &end)
    {
        return crc16(&*begin, end - begin);
    }
#endif

protected:
    static const uint8_t __table_crc_hi[];
    static const uint8_t __table_crc_lo[];
};

#endif // __SIMPLE_PROTOCOL_IMPL_H__
