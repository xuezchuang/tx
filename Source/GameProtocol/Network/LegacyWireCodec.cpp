#include "Network/LegacyWireCodec.h"

#include "HAL/UnrealMemory.h"

namespace
{
	void WriteUInt16LittleEndian(uint8* Destination, uint16 Value)
	{
		Destination[0] = static_cast<uint8>(Value & 0xffu);
		Destination[1] = static_cast<uint8>((Value >> 8u) & 0xffu);
	}

	void WriteUInt32LittleEndian(uint8* Destination, uint32 Value)
	{
		Destination[0] = static_cast<uint8>(Value & 0xffu);
		Destination[1] = static_cast<uint8>((Value >> 8u) & 0xffu);
		Destination[2] = static_cast<uint8>((Value >> 16u) & 0xffu);
		Destination[3] = static_cast<uint8>((Value >> 24u) & 0xffu);
	}

	uint16 ReadUInt16LittleEndian(const uint8* Source)
	{
		return static_cast<uint16>(Source[0])
			| (static_cast<uint16>(Source[1]) << 8u);
	}

	uint32 ReadUInt32LittleEndian(const uint8* Source)
	{
		return static_cast<uint32>(Source[0])
			| (static_cast<uint32>(Source[1]) << 8u)
			| (static_cast<uint32>(Source[2]) << 16u)
			| (static_cast<uint32>(Source[3]) << 24u);
	}
}

namespace GameProtocol::LegacyWire
{
	TArray<uint8> EncodeFrame(uint16 Command, TConstArrayView<uint8> Payload, uint8 RCode)
	{
		check(Payload.Num() <= MAX_int32 - HeaderSize);

		const int32 TotalLength = HeaderSize + Payload.Num();
		TArray<uint8> Frame;
		Frame.SetNumUninitialized(TotalLength);

		Frame[0] = static_cast<uint8>('D') ^ RCode;
		Frame[1] = static_cast<uint8>('E') ^ RCode;

		const uint32 EncodedLength = static_cast<uint32>(TotalLength) ^ static_cast<uint32>(RCode);
		WriteUInt32LittleEndian(Frame.GetData() + 2, EncodedLength);

		const uint16 EncodedCommand = Command ^ static_cast<uint16>(RCode);
		WriteUInt16LittleEndian(Frame.GetData() + 6, EncodedCommand);

		if (!Payload.IsEmpty())
		{
			FMemory::Memcpy(Frame.GetData() + HeaderSize, Payload.GetData(), Payload.Num());
		}

		return Frame;
	}

	EDecodeResult TryDecode(TArray<uint8>& Buffer, FDecodedFrame& OutFrame, uint8 RCode, uint32 MaxFrameSize)
	{
		if (Buffer.Num() < 2)
		{
			return EDecodeResult::NeedMore;
		}

		const uint8 ExpectedMagic0 = static_cast<uint8>('D') ^ RCode;
		const uint8 ExpectedMagic1 = static_cast<uint8>('E') ^ RCode;
		if (Buffer[0] != ExpectedMagic0 || Buffer[1] != ExpectedMagic1)
		{
			return EDecodeResult::InvalidMagic;
		}

		if (Buffer.Num() < HeaderSize)
		{
			return EDecodeResult::NeedMore;
		}

		const uint32 TotalLength = ReadUInt32LittleEndian(Buffer.GetData() + 2)
			^ static_cast<uint32>(RCode);
		if (TotalLength < static_cast<uint32>(HeaderSize)
			|| TotalLength > MaxFrameSize
			|| TotalLength > static_cast<uint32>(MAX_int32))
		{
			return EDecodeResult::InvalidLength;
		}

		const int32 FrameLength = static_cast<int32>(TotalLength);
		if (Buffer.Num() < FrameLength)
		{
			return EDecodeResult::NeedMore;
		}

		OutFrame.Command = ReadUInt16LittleEndian(Buffer.GetData() + 6)
			^ static_cast<uint16>(RCode);

		const int32 PayloadLength = FrameLength - HeaderSize;
		OutFrame.Payload.SetNumUninitialized(PayloadLength);
		if (PayloadLength > 0)
		{
			FMemory::Memcpy(OutFrame.Payload.GetData(), Buffer.GetData() + HeaderSize, PayloadLength);
		}

		Buffer.RemoveAt(0, FrameLength, EAllowShrinking::No);
		return EDecodeResult::FrameReady;
	}
}
