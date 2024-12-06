#ifndef __SIMPLE_DATAGRAM_PROTOCOL_BUFFER_H__
#define __SIMPLE_DATAGRAM_PROTOCOL_BUFFER_H__

#include <stdint.h>
#include <cstddef>
#include <type_traits>
#include <vector>
#include "sdp_ring_buffer.h"

class SimpleDatagramProtocol
{
private:

public:
    SimpleDatagramProtocol()
    {
    }

    virtual ~SimpleDatagramProtocol()
    {
    }
};

#endif // __SIMPLE_DATAGRAM_PROTOCOL_BUFFER_H__