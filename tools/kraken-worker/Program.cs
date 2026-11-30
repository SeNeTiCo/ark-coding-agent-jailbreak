// ARK adapter, GPL-3.0-or-later. Decoder upstream remains unmodified.
using LibProsperoPkg.PFS.Compression.Oodle;
using System.Buffers.Binary;

try
{
    using var input = Console.OpenStandardInput();
    using var output = Console.OpenStandardOutput();
    byte[] header = new byte[16];
    input.ReadExactly(header);
    uint size = BinaryPrimitives.ReadUInt32LittleEndian(header);
    uint flags = BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(4));
    uint split = BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(8));
    uint packedSize = BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(12));
    if (size == 0 || size > 0x40000 || packedSize == 0 || packedSize > 0x100000 || flags > 255 || split > int.MaxValue)
        return 2;
    byte[] packed = new byte[packedSize], decoded = new byte[size];
    input.ReadExactly(packed);
    var status = KrakenDecoder.DecodeBlock(packed, (int)flags, (int)split, decoded);
    if (status != KrakenDecodeStatus.Success)
    {
        Console.Error.WriteLine($"LibProsperoPKG Kraken: {status}");
        return 10 + (int)status;
    }
    output.Write(decoded);
    return 0;
}
catch (EndOfStreamException) { return 2; }
catch (Exception e)
{
    Console.Error.WriteLine($"Kraken: {e.GetType().Name}: {e.Message}");
    return 3;
}
