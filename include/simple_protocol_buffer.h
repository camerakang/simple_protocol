#ifndef __SIMPLE_PROTOCOL_BUFFER__
#define __SIMPLE_PROTOCOL_BUFFER__

#include <stdint.h>
#include <cstddef>
#include <type_traits>
#include <vector>
#include <cstring>

class SimpleProtocolBuffer
{
public:
    class Iterator;
    friend class Iterator;

    typedef uint8_t value_type;             // 数据类型
    typedef size_t size_type;               // 容量类型
    typedef size_t index_type;              // 索引类型
    typedef uint8_t &reference;             // 数据引用类型
    typedef const uint8_t &const_reference; // 数据常量引用类型
    typedef uint8_t *pointer;               // 数据指针类型
    typedef const uint8_t *const_pointer;   // 数据常量指针类型

    using iterator = class Iterator;

    SimpleProtocolBuffer() = default;

    SimpleProtocolBuffer(size_type max_size)
    {
        resize(max_size);
    }

    virtual ~SimpleProtocolBuffer()
    {
        if (__buf)
        {
            delete[] __buf;
        }
    }

    /// @brief 初始化
    /// @param max_size 最大缓冲区大小
    void resize(size_type max_size)
    {
        if (!__is_power_of_two(__capacity))
        {
            __capacity = __roundup_power_of_two(__capacity);
        }

        // 容量不变，清空数据
        if (__buf && max_size == __capacity)
        {
            __tail = 0;
            __head = 0;
            return;
        }

        // 重新分配内存
        if (__buf)
        {
            delete[] __buf;
            __buf = nullptr;
        }

        __buf = new value_type[__capacity];
        __size_end_pos = __capacity - 1;
        __tail = 0;
        __head = 0;
    }

    /// @brief 读取当前的缓存区域容量
    /// @return 数据最大长度，如果需要得到相关的字节数量，需要再乘以数据类型对应的字节长度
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
    /// @return 数据长度
    inline const size_type size() const
    {
        return __tail - __head;
    }

    /// @brief 查询可以使用的缓存长度
    /// @return 可用缓存长度
    inline const size_type remain() const
    {
        return __capacity - __tail + __head;
    }

    /// @brief 向缓存的尾部增加数据
    /// @param data 数据源地址
    /// @param sz 数据长度
    /// @return 是否成功
    const bool push_back(std::vector<value_type> &data, const size_type sz)
    {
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
        memcpy(data, __buf + __head_pos(), i);
        memcpy(data + i, __buf, sz - i);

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
            return std::vector<value_type>();
        }
        if (sz > size())
        {
            sz = size();
        }

        std::vector<value_type> vec_data;

        size_type i = std::min(sz, __capacity - __head_pos());

        std::copy(__buf + __head_pos(), __buf + __head_pos() + i, vec_data.end());
        std::copy(__buf, __buf + sz - i, vec_data.end());

        __head += sz;
        return vec_data;
    }

    /// @brief 从head开始读取1个数据，不会删除数据
    /// @param pos 需要读取数据的起始位置
    /// @return 返回读取的数据，如果为空，则表示没有数据可读取
    value_type read(size_type pos)
    {
        return __buf[__mod(pos + __head)];
    }

    /// @brief 从head开始读取sz个数据，不会删除数据
    /// @param start_pos 需要读取数据的起始位置
    /// @param sz 需要读取的数据个数
    /// @return 返回读取的数据，如果为空，则表示没有数据可读取
    std::vector<value_type> read(size_type start_pos, size_type sz)
    {
        if (!sz || is_empty())
        {
            return std::vector<value_type>();
        }
        if (sz > size() - start_pos)
        {
            sz = size() - start_pos;
        }

        std::vector<value_type> vec_data;
        vec_data.reserve(sz);

        auto tmp_head_pos = __mod(__head + start_pos);
        size_type i = std::min(sz, __capacity - tmp_head_pos);
        std::copy(__buf + tmp_head_pos, __buf + tmp_head_pos + i, vec_data.end());
        std::copy(__buf, __buf + sz - i, vec_data.end());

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
        explicit Iterator(SimpleProtocolBuffer *ptr, index_type pos) : obj_ptr(ptr), pos_idx{pos} {}

        /// @brief 重载解引用运算符
        /// @return 返回指定位置的值的引用
        reference operator*()
        {
            return obj_ptr->__buf[pos_idx];
        }

        /// @brief 重载箭头运算符
        /// @return 返回指定位置的值的引用
        pointer operator->()
        {
            return &obj_ptr->__buf[pos_idx];
        }

        /// @brief 前缀自增运算符
        /// @return 返回指定位置的值的引用
        Iterator &operator++()
        {
            ++pos_idx;
            return *this;
        }

        /// @brief 后缀自增运算符
        /// @return 返回指定位置的值的引用
        Iterator operator++(int)
        {
            ++pos_idx;
            return *this;
        }

        /// @brief 随机访问支持
        /// @param n 随机访问的位置
        /// @return 返回指定位置的值的引用
        Iterator operator+(ptrdiff_t n) const
        {
            return Iterator(obj_ptr, pos_idx + n);
        }

        /// @brief 加法赋值运算符
        /// @param n 随机访问的位置
        /// @return 返回指定位置的值的引用
        Iterator &operator+=(ptrdiff_t n)
        {
            pos_idx += n;
            return *this;
        }

        /// @brief 减法运算符
        /// @param n 随机访问的位置
        /// @return 返回指定位置的值的引用
        Iterator operator-(ptrdiff_t n) const
        {
            return Iterator(obj_ptr, pos_idx - n);
        }

        /// @brief 减法赋值运算符
        /// @param n 随机访问的位置
        /// @return 返回指定位置的值的引用
        Iterator &operator-=(ptrdiff_t n)
        {
            pos_idx -= n;
            return *this;
        }

        /// @brief 随机访问支持
        /// @param n 随机访问的位置
        /// @return 返回指定位置的值的引用
        reference operator[](ptrdiff_t n)
        {
            return obj_ptr->operator[](n);
        }

        // 比较运算符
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
        SimpleProtocolBuffer *obj_ptr{nullptr};
        index_type pos_idx{0}; // 记录当前位置
    };

private:
    value_type *__buf{nullptr}; // 缓存区
    size_type __capacity{2};    // 缓存容量
    volatile size_type __tail{0};
    volatile size_type __head{0};

    size_type __size_end_pos{1}; // 数据总长度-1，__size-1

    /// @brief 读取当前缓存指针所在位置
    /// @param pos 需要读取的值
    /// @return 在缓存中的位置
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

    /// @brief 计算为2的平方数
    /// @param num 需要判读的值
    /// @return 返回是否成功
    inline const int __is_power_of_two(size_type num) const
    {
        if (num < 2)
        {
            return 0;
        }
        return (num & (num - 1)) == 0;
    }

    /// @brief 寻找最接近参数的2的平方数
    /// @param num 需要处理的值
    /// @return 2的平方数
    inline size_type __roundup_power_of_two(size_type num)
    {
        if (num == 0)
        {
            return 2;
        }
        int i = 0;
        for (; num != 0; ++i)
        {
            num >>= 1;
        }
        return 1U << i;
    }
};

#endif // __SIMPLE_PROTOCOL_BUFFER__