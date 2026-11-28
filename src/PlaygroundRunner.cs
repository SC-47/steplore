using System;
using System.IO;
using System.Linq;
using System.Text.Json;

internal static partial class PlaygroundRunner
{
    private record Test(int[] Values, int Target = 0);

    public static int Main(string[] args)
    {
        using var trace = new StreamWriter("trace.jsonl") { AutoFlush = true };
        var search = args[0] == "search";
        var tests = File.ReadAllLines("cases.txt").Select(line =>
        {
            var fields = Array.ConvertAll(line.Split(' '), int.Parse);
            return new Test(fields[1..], fields[0]);
        }).ToArray();

        var passed = 0;
        try
        {
            for (var i = 0; i < tests.Length; i++)
            {
                var test = tests[i];
                var values = (int[])test.Values.Clone();
                var operations = 0;
                var a = new TracedArray(values, search, (index, value) =>
                {
                    if (++operations > 5000)
                        throw new InvalidOperationException("The array operation limit (5000 per case) was exceeded.");
                    if (i == 0 && (search || value.HasValue))
                        trace.WriteLine(JsonSerializer.Serialize(new { index, value }));
                });
                var result = Invoke(a, test.Target);
                var expected = (int[])test.Values.Clone();
                if (!search)
                    Array.Sort(expected);

                var valid = search
                    ? result == -1 ? Array.IndexOf(expected, test.Target) == -1
                                   : result >= 0 && result < expected.Length && expected[result] == test.Target
                    : values.AsSpan().SequenceEqual(expected);

                if (i == 0)
                    trace.WriteLine(JsonSerializer.Serialize(new { primary = true, valid, result, values }));
                if (!valid)
                {
                    var indices = Enumerable.Range(0, expected.Length)
                        .Where(index => expected[index] == test.Target).ToArray();
                    trace.WriteLine(JsonSerializer.Serialize(new
                    {
                        verdict = true, passed, total = tests.Length, input = test.Values, target = test.Target,
                        expected = search ? JsonSerializer.Serialize(indices.Length == 0 ? new[] { -1 } : indices)
                                          : JsonSerializer.Serialize(expected),
                        actual = search ? result.ToString() : JsonSerializer.Serialize(values)
                    }));
                    return 0;
                }
                passed++;
            }
            trace.WriteLine(JsonSerializer.Serialize(new { verdict = true, passed, total = tests.Length }));
            return 0;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error);
            return 1;
        }
    }
}

// Slices share storage so a recursive call records absolute indices.
internal sealed class TracedArray
{
    private readonly int[] values;
    private readonly int offset;
    private readonly bool readOnly;
    private readonly Action<int, int?> record;

    public TracedArray(int[] values, bool readOnly, Action<int, int?> record)
        : this(values, 0, values.Length, readOnly, record) { }

    private TracedArray(int[] values, int offset, int length, bool readOnly, Action<int, int?> record)
    {
        this.values = values;
        this.offset = offset;
        this.readOnly = readOnly;
        this.record = record;
        Length = length;
    }

    public int Length { get; }

    public int this[int index]
    {
        get
        {
            var position = Position(index);
            record(position, null);
            return values[position];
        }
        set
        {
            if (readOnly)
                throw new InvalidOperationException("The search input is read-only.");
            var position = Position(index);
            record(position, value);
            values[position] = value;
        }
    }

    public int this[Index index]
    {
        get => this[index.GetOffset(Length)];
        set => this[index.GetOffset(Length)] = value;
    }

    public TracedArray this[Range range]
    {
        get
        {
            var (start, length) = range.GetOffsetAndLength(Length);
            return new TracedArray(values, offset + start, length, readOnly, record);
        }
    }

    public void CopyFrom(ReadOnlySpan<int> source)
    {
        if (source.Length > Length)
            throw new ArgumentException("The destination is too short.");
        for (var i = 0; i < source.Length; i++)
            this[i] = source[i];
    }

    public void CopyTo(Span<int> destination)
    {
        if (destination.Length < Length)
            throw new ArgumentException("The destination is too short.");
        for (var i = 0; i < Length; i++)
            destination[i] = this[i];
    }

    private int Position(int index)
    {
        if ((uint)index >= (uint)Length)
            throw new IndexOutOfRangeException();
        return offset + index;
    }
}
