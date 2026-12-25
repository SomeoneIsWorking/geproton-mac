// FNA's first compressed loads on several threads at once: builds LzxDecoder on each, then checks its table.
// Usage: content_threads.exe <FNA.dll> <threads> <microseconds between them>. Exit 1 and "BAD" when the table is wrong,
// which FNA before 527c958 gave in about 1 run of 70: run it a few hundred times. .NET Framework 4, /platform:x86.
using System; using System.Reflection; using System.Threading; using System.Diagnostics;
class ContentThreads {
  static int Main(string[] a) {
    if (a.Length != 3) { Console.WriteLine("usage: content_threads.exe <FNA.dll> <threads> <microseconds between them>"); return a.Length == 1 && a[0] == "--help" ? 0 : 2; }
    Type decoder = Assembly.LoadFrom(a[0]).GetType("Microsoft.Xna.Framework.Content.LzxDecoder", true);
    var make = decoder.GetConstructors(BindingFlags.Instance | BindingFlags.Public)[0];
    int n = int.Parse(a[1]), ready = 0, go = 0; long gap = long.Parse(a[2]) * Stopwatch.Frequency / 1000000, start = 0;
    var threads = new Thread[n];
    for (int i = 0; i < n; i++) {
      int k = i;
      threads[i] = new Thread(() => {
        Interlocked.Increment(ref ready); while (Thread.VolatileRead(ref go) == 0) { }
        while (Stopwatch.GetTimestamp() < start + k * gap) { }
        make.Invoke(new object[] { 16 });
      });
      threads[i].Start();
    }
    while (Thread.VolatileRead(ref ready) < n) Thread.Sleep(0);
    start = Stopwatch.GetTimestamp() + Stopwatch.Frequency / 1000; Thread.VolatileWrite(ref go, 1);
    foreach (var t in threads) t.Join();
    var table = (uint[])decoder.GetField("position_base", BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic).GetValue(null);
    uint right = 0;
    for (int i = 0; i <= 50; right += 1u << (i < 4 ? 0 : Math.Min(17, i / 2 - 1)), i++)
      if (table[i] != right) { Console.WriteLine("BAD at {0}: {1}, not {2}", i, table[i], right); return 1; }
    Console.WriteLine("ok"); return 0;
  }
}
