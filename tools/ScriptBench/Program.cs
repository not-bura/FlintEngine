using System;
using System.Diagnostics;
using System.Numerics;
using System.Runtime.InteropServices;

static float Step(float x) => x * 0.99991f + 0.001f;

static float Local(float n)
{
    float x = 0;
    while (n > 0)
    {
        x = x * 0.99991f + 0.001f;
        n -= 1;
    }
    return x;
}

static float Linked(float n)
{
    float x = 0;
    while (n > 0)
    {
        x = Step(x);
        n -= 1;
    }
    return x;
}

static float Branch(float n)
{
    float x = 0;
    while (n > 0)
    {
        if (x < 5) x += 0.0625f;
        else x -= 1.125f;
        n -= 1;
    }
    return x;
}

static float Mixed(float n)
{
    float x = 17;
    float score = 0;
    while (n > 0)
    {
        x += x;
        if (x > 1000003)
        {
            x -= 1000003;
            score += 1;
        }
        else
        {
            score -= 1;
        }
        n -= 1;
    }
    return score + x;
}

foreach (var fn in new Func<float, float>[] { Local, Linked, Branch, Mixed })
{
    var times = new double[11];
    float value = 0;
    for (int i = -3; i < times.Length; ++i)
    {
        long start = Stopwatch.GetTimestamp();
        value = fn(250000);
        double elapsed = Stopwatch.GetElapsedTime(start).TotalNanoseconds;
        if (i >= 0) times[i] = elapsed / 250000;
    }
    Array.Sort(times);
    Console.WriteLine($"{fn.Method.Name} {BitConverter.SingleToUInt32Bits(value)} {times[5]} ns/iteration");
}

var data = new float[250000];
foreach (bool vector in new[] { false, true })
{
    var times = new double[11];
    for (int i = -3; i < times.Length; ++i)
    {
        for (int j = 0; j < data.Length; ++j) data[j] = j * 0.125f;
        long start = Stopwatch.GetTimestamp();
        int k = 0;
        if (vector)
        {
            var lanes = MemoryMarshal.Cast<float, Vector<float>>(data);
            foreach (ref var x in lanes) x = x * 0.99991f + new Vector<float>(0.001f);
            k = lanes.Length * Vector<float>.Count;
        }
        for (; k < data.Length; ++k) data[k] = Step(data[k]);
        double elapsed = Stopwatch.GetElapsedTime(start).TotalNanoseconds;
        if (i >= 0) times[i] = elapsed / data.Length;
    }
    uint hash = 0;
    foreach (float x in data) hash = unchecked(hash * 31 + BitConverter.SingleToUInt32Bits(x));
    Array.Sort(times);
    Console.WriteLine($"Batch{(vector ? "SIMD" : "Scalar")} {hash} {times[5]} ns/element");
}
