// What a .NET Framework 4 program leans on: exceptions, faults turned into exceptions, threads and the garbage collector.
// Build with the csc.exe of an installed framework, /platform:x64 and x86.
using System; using System.Threading; using System.Collections.Generic;
class Hello {
  static void Main() {
    Console.WriteLine("clr {0}, {1} bits", Environment.Version, IntPtr.Size * 8);
    var seen = new Dictionary<int, string>(); for (int i = 0; i < 200000; i++) seen[i % 5000] = new string('x', i % 50);
    int caught = 0; for (int i = 0; i < 200; i++) try { throw new InvalidOperationException("n" + i); } catch (InvalidOperationException) { caught++; }
    try { object o = null; o.ToString(); } catch (NullReferenceException) { caught++; }
    try { int z = 0; Console.WriteLine(1 / z); } catch (DivideByZeroException) { caught++; }
    long sum = 0; var threads = new Thread[8];
    for (int t = 0; t < 8; t++) { threads[t] = new Thread(() => { for (int i = 0; i < 100000; i++) Interlocked.Add(ref sum, new byte[i % 100].Length); }); threads[t].Start(); }
    foreach (var t in threads) t.Join(); GC.Collect();
    Console.WriteLine("caught {0} (202), sum {1} (39600000), kept {2}", caught, sum, seen.Count);
  }
}
