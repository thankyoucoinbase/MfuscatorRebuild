using System;
using System.IO;
using System.Linq;
using System.Reflection;
using UnityEngine;

// Runtime probe: exercises metadata (type/method names, string literals, reflection) and writes a report.
public static class Probe
{
    private const string Literal = "Mfuscator probe literal: \u00e9\u4e2d\u00df ok";

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    private static void Run()
    {
        string outPath = Path.Combine(Path.GetDirectoryName(Application.dataPath), "probe.txt");
        try
        {
            var asm = typeof(Probe).Assembly;
            var types = asm.GetTypes().Select(t => t.FullName).OrderBy(n => n).ToArray();
            var method = typeof(Probe).GetMethod(nameof(Add), BindingFlags.NonPublic | BindingFlags.Static);
            int sum = (int)method.Invoke(null, new object[] { 2, 3 });
            var lines = new[]
            {
                "OK",
                "literal=" + Literal,
                "types=" + string.Join(",", types),
                "add=" + sum,
                "assemblies=" + AppDomain.CurrentDomain.GetAssemblies().Length,
                "enum=" + DayOfWeek.Friday,
            };
            File.WriteAllLines(outPath, lines);
        }
        catch (Exception e)
        {
            File.WriteAllText(outPath, "FAIL " + e);
        }
        Application.Quit(0);
    }

    private static int Add(int a, int b) => a + b;
}
