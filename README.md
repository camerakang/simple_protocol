# SIMPLE PROTOCOL协议说明

## 1 概述
简易协议类型，用于定义简易协议的类型，包括同步头、通道描述类型、长度描述类型等。
[SYNC_HEADER | FRAME_LEN | CHANNEL | DATA | CRC16]
FRAME_LEN是CHANNEL、DATA和CRC16的长度；
CRC16是包含了FRAME_LEN、CHANNEL和DATA三个部分的CRC16校验值。

## 2 使用方法


## 3 注意事项

