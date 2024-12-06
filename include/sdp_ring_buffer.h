#ifndef __SDP_RING_BUFFER_H__
#define __SDP_RING_BUFFER_H__

#include <stdint.h>
#include <cstddef>
#include <type_traits>
#include <vector>
#include <cstring>
#include <algorithm>

class SDPRingBuffer
{
public:
    class Iterator;
    friend class Iterator;

    using value_type = uint8_t;
    using size_type = size_t;
    using index_type = size_t;
    using reference = uint8_t &;
    using const_reference = const uint8_t &;
    using pointer = uint8_t *;
    using const_pointer = const uint8_t *;

    using iterator = Iterator;

    SDPRingBuffer() = default;

    SDPRingBuffer(size_type max_size)
    {
        resize(max_size);
    }

    virtual ~SDPRingBuffer()
    {
        delete[] __buf;
    }

    /// @brief 重新设置缓冲区大小
    /// @param max_size 目标大小
    void resize(size_type max_size)
    {
        if (!__is_power_of_two(max_size))
        {
            max_size = __roundup_power_of_two(max_size);
        }

        delete[] __buf;
        __buf = new value_type[max_size];
        __capacity = max_size;
        __size_end_pos = __capacity - 1;
        __tail = 0;
        __head = 0;
    }

    /// @brief 读取当前的缓存区域容量
    /// @return 返回当前缓冲区容量，以字节为单位
    inline const size_type capacity() const
    {
        return __capacity;
    }

    /// @brief 判断缓存是否为空
    /// @return 是否为空
    inline const bool is_empty() const
    {
        return __head == __tail;
    }

    /// @brief 判断缓存是否已经满了
    /// @return 是否已满
    inline const bool is_full() const
    {
        return __capacity == (__tail - __head);
    }

    /// @brief 查询当前的数据长度
    /// @return 数据长度，以字节为单位
    inline const size_type size() const
    {
        return __tail - __head;
    }

    /// @brief 查询可以使用的缓存长度
    /// @return 可用缓存长度，以字节为单位
    inline const size_type remain() const
    {
        return __capacity - (__tail - __head);
    }

    /// @brief 清空当前的缓存
    void clear()
    {
        __head = __tail;
    }

    /// @brief 向缓存的尾部增加数据
    /// @param data 数据源地址
    /// @param sz 数据长度
    /// @return 是否成功
    const bool push_back(const std::vector<value_type> &data)
    {
        size_type sz = data.size();
        if (sz > remain())
        {
            return false;
        }

        size_type i = std::min(sz, __capacity - __tail_pos());

        std::copy(data.begin(), data.begin() + i, __buf + __head_pos());
        std::copy(data.begin() + i, data.begin() + sz, __buf + __head_pos() + i);

        __tail += sz;

        return true;
    }

    /// @brief 向缓存的尾部增加数据
    /// @param pos 插入位置
    /// @param data 数据源地址
    bool insert(size_type pos, const std::vector<value_type> &data)
    {
        size_type data_size = data.size();

        // 检查插入位置的有效性
        if (pos > size())
        {
            return false;
        }

        // 检查是否有足够的空间
        if (data_size > remain())
        {
            return false;
        }

        size_type tail_pos = __tail_pos();
        size_type head_pos = __head_pos();
        size_type insert_pos = (__head + pos) & __size_end_pos; // 计算插入位置

        // 需要移动数据
        if (data_size + size() > __capacity)
        {
            return false; // 不应该到达这里，因为之前已经检查了 remain()
        }

        // 移动数据以腾出空间
        if (insert_pos < tail_pos)
        {
            // 直接在同一块内存中移动
            size_type move_size = tail_pos - insert_pos;
            std::memmove(__buf + insert_pos + data_size, __buf + insert_pos, move_size);
        }
        else
        {
            // 将尾部数据移动到开始位置
            size_type move_size = __capacity - insert_pos;
            std::memmove(__buf + insert_pos + data_size, __buf + insert_pos, move_size);
            std::memmove(__buf, __buf + insert_pos, tail_pos - insert_pos);
        }

        // 复制数据到指定位置
        std::copy(data.begin(), data.end(), __buf + insert_pos);

        // 更新尾指针
        __tail += data_size;

        return true;
    }

    /// @brief 从head开始弹出指定长度的数据，会删除被读取出来的数据
    /// @param data 数据接收地址
    /// @param sz 需要弹出的数据长度
    /// @return 返回实际弹出的数据长度，如果为0，则表示没有数据可弹出
    const size_type pop_head(value_type *data, size_type sz)
    {
        if (is_empty())
        {
            return 0;
        }
        if (sz > size())
        {
            sz = size();
        }

        size_type i = std::min(sz, __capacity - __head_pos());
        std::memcpy(data, __buf + __head_pos(), i);
        std::memcpy(data + i, __buf, sz - i);

        __head += sz;
        return sz;
    }

    /// @brief 从head开始弹出指定长度的数据，不会删除被读取出来的数据
    /// @param sz 需要弹出的数据长度
    /// @return 返回实际弹出的数据长度，如果为0，则表示没有数据可弹出
    std::vector<value_type> pop_head(size_type sz)
    {
        if (is_empty())
        {
            return {};
        }
        if (sz > size())
        {
            sz = size();
        }

        std::vector<value_type> vec_data;
        vec_data.reserve(sz);

        size_type i = std::min(sz, __capacity - __head_pos());
        vec_data.insert(vec_data.end(), __buf + __head_pos(), __buf + __head_pos() + i);
        vec_data.insert(vec_data.end(), __buf, __buf + sz - i);

        __head += sz;
        return vec_data;
    }

    /// @brief 从head开始读取1个数据，不会删除数据
    /// @param pos 需要读取数据的起始位置
    /// @return 返回读取的数据，如果为空，则表示没有数据可读取
    value_type read(size_type pos) const
    {
        return __buf[__mod(pos + __head)];
    }

    /// @brief 从head开始读取sz个数据，不会删除数据
    /// @param start_pos 需要读取数据的起始位置
    /// @param sz 需要读取的数据个数
    /// @return 返回读取的数据，如果为空，则表示没有数据可读取
    std::vector<value_type> read(size_type start_pos, size_type sz) const
    {
        if (!sz || is_empty())
        {
            return {};
        }
        if (sz > size() - start_pos)
        {
            sz = size() - start_pos;
        }

        std::vector<value_type> vec_data;
        vec_data.reserve(sz);

        auto tmp_head_pos = __mod(__head + start_pos);
        size_type i = std::min(sz, __capacity - tmp_head_pos);
        vec_data.insert(vec_data.end(), __buf + tmp_head_pos, __buf + tmp_head_pos + i);
        vec_data.insert(vec_data.end(), __buf, __buf + sz - i);

        return vec_data;
    }

    /// @brief 删除指定的数据
    /// @param sz 数据长度，从head开始计算
    /// @return 删除数据的长度
    const size_type drain(size_type sz)
    {
        if (sz > size())
        {
            sz = size();
        }
        __head += sz;
        return sz;
    }

    /// @brief 通过[]来访问元素
    ///        注意：此功能不进行越界处理，需要使用者自行判断
    /// @param pos 读取数组位置
    /// @return 返回指定地址的值的引用
    template <typename _IdxType, typename = std::enable_if<
                                     std::is_integral<_IdxType>::value ||
                                     std::is_unsigned<_IdxType>::value>>
    inline value_type &operator[](const _IdxType pos)
    {
        return __buf[__mod(pos + __head)];
    }

    /// @brief 返回一个迭代器的开始位置
    /// @return 迭代器的开始位置
    iterator begin()
    {
        return Iterator(this, __head);
    }

    /// @brief 返回一个迭代器的结束位置
    /// @return 迭代器的结束位置
    iterator end()
    {
        return Iterator(this, __tail);
    }

    /// @brief 迭代器实现
    class Iterator
    {
    public:
        explicit Iterator(SDPRingBuffer *ptr, index_type pos) : obj_ptr(ptr), pos_idx(pos) {}

        reference operator*()
        {
            return obj_ptr->__buf[pos_idx];
        }

        pointer operator->()
        {
            return &obj_ptr->__buf[pos_idx];
        }

        Iterator &operator++()
        {
            ++pos_idx;
            return *this;
        }

        Iterator operator++(int)
        {
            Iterator temp = *this;
            ++pos_idx;
            return temp;
        }

        Iterator operator+(ptrdiff_t n) const
        {
            return Iterator(obj_ptr, pos_idx + n);
        }

        Iterator &operator+=(ptrdiff_t n)
        {
            pos_idx += n;
            return *this;
        }

        reference operator[](ptrdiff_t n)
        {
            return obj_ptr->operator[](n);
        }

        bool operator==(const Iterator &other) const
        {
            return pos_idx == other.pos_idx;
        }

        bool operator!=(const Iterator &other) const
        {
            return pos_idx != other.pos_idx;
        }

        bool operator<(const Iterator &other) const
        {
            return pos_idx < other.pos_idx;
        }

        bool operator>(const Iterator &other) const
        {
            return pos_idx > other.pos_idx;
        }

        bool operator<=(const Iterator &other) const
        {
            return pos_idx <= other.pos_idx;
        }

        bool operator>=(const Iterator &other) const
        {
            return pos_idx >= other.pos_idx;
        }

    private:
        SDPRingBuffer *obj_ptr{nullptr};
        index_type pos_idx{0};
    };

private:
    value_type *__buf{nullptr};
    size_type __capacity{2};
    size_type __tail{0};
    size_type __head{0};

    size_type __size_end_pos{1};

    inline const size_type __mod(size_type pos) const
    {
        return (pos & __size_end_pos);
    }

    inline const size_type __head_pos() const
    {
        return __mod(__head);
    }

    inline const size_type __tail_pos() const
    {
        return __mod(__tail);
    }

    inline const bool __is_power_of_two(size_type num) const
    {
        return (num > 1) && ((num & (num - 1)) == 0);
    }

    inline size_type __roundup_power_of_two(size_type num)
    {
        if (num == 0)
            return 2;
        int i = 0;
        for (; num != 0; ++i)
        {
            num >>= 1;
        }
        return 1U << i;
    }
};

#endif // __SDP_RING_BUFFER_H__
