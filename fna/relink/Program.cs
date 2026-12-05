// fna-relink: point an XNA 4.0 game's assemblies at FNA instead of Microsoft's XNA Framework.
//
// Usage: <runner>/bin/wine <runner>/fna/relink/fna-relink.exe <fna-dir> <in-dir> <out-dir> <file>...
//   A .NET Framework 4.0 program: it runs in the game's prefix under the runner's own Wine, so no
//   host needs a .NET runtime. Directories are Windows paths (Z:\Users\…); file names are bare.
//   Reads each named assembly (DustAET.exe, its own .dll files) from in-dir and writes the relinked
//   copy to out-dir. Every type the game takes from a Microsoft.Xna.Framework* assembly is taken from
//   the FNA assembly in fna-dir that defines it: FNA.dll, or FNA.NetStub.dll for XNA's Xbox Live types
//   (GamerServices and Net, some of which XNA keeps in Microsoft.Xna.Framework.Game). FNA keeps XNA's
//   namespaces and type names. Strong-name signatures are dropped: the assembly no longer matches them.
//   Prints one line per file with the references it moved, and every XNA type neither FNA assembly
//   defines; any such type makes the exit status 1, since the game would fail to load it.
//   Known fixes for code that only works against Microsoft's XNA (Fixes below) are applied by method
//   name, each printed when it is; a fix whose method is missing also makes the status 1. An assembly
//   with no XNA reference is copied unchanged, and a file that isn't .NET is skipped (nothing written),
//   so every .exe and .dll of an install can be named. Status 2 is a usage error.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

// Methods made empty, by assembly name and "Namespace.Type::Method", with why.
var fixes = new Dictionary<string, KeyValuePair<string, string>[]>
{
    // Dust: An Elysian Tail's Steam build overwrites XNA's GraphicsAdapter.IsProfileSupported (public and
    // private overloads) in memory with methods returning true, to skip XNA's HiDef check. FNA has no
    // private overload, so the lookup is null and the game stops; FNA needs no such check skipped, and
    // patching its compiled code would be unsafe anyway.
    ["SteamWrapped"] = new[] { new KeyValuePair<string, string>("SteamWrapped.SteamWraps::chk",
        "overwrites XNA's GraphicsAdapter.IsProfileSupported in memory; FNA needs no HiDef check skipped") },
};

if (args.Length < 4)
{
    Console.Error.WriteLine("usage: fna-relink <fna-dir> <in-dir> <out-dir> <file>...");
    return 2;
}
string fnaDir = args[0], inDir = args[1], outDir = args[2];
static bool IsXna(string name) => name == "Microsoft.Xna.Framework" || name.StartsWith("Microsoft.Xna.Framework.");

// Which FNA assembly defines each type, by full name ('/' for nested types, as Cecil names them).
var definedIn = new Dictionary<string, string>();
foreach (string name in new[] { "FNA", "FNA.NetStub" })
{
    using var fna = AssemblyDefinition.ReadAssembly(Path.Combine(fnaDir, name + ".dll"));
    foreach (TypeDefinition type in fna.MainModule.GetTypes())
        if (type.IsPublic || type.IsNestedPublic)
            if (!definedIn.ContainsKey(type.FullName)) definedIn[type.FullName] = name;
    foreach (ExportedType forwarded in fna.MainModule.ExportedTypes)
        if (!definedIn.ContainsKey(forwarded.FullName)) definedIn[forwarded.FullName] = name;
}

Directory.CreateDirectory(outDir);
var resolver = new DefaultAssemblyResolver();
resolver.AddSearchDirectory(inDir);
int status = 0;
foreach (string file in args.Skip(3))
{
    string source = Path.Combine(inDir, file), dest = Path.Combine(outDir, file);
    AssemblyDefinition assembly;
    try
    {
        assembly = AssemblyDefinition.ReadAssembly(source,
            new ReaderParameters { AssemblyResolver = resolver, InMemory = true });
    }
    catch (BadImageFormatException)
    {
        // A native DLL beside the game: nothing to relink, and nothing written for it.
        Console.WriteLine($"{file}: not a .NET assembly, skipped");
        continue;
    }
    using var _ = assembly;
    var moved = new SortedSet<string>();
    var missing = new SortedSet<string>();
    foreach (ModuleDefinition module in assembly.Modules)
    {
        var xna = module.AssemblyReferences.Where(r => IsXna(r.Name)).ToList();
        if (xna.Count == 0) continue;
        var targets = new Dictionary<string, AssemblyNameReference>();
        AssemblyNameReference TargetRef(string name)
        {
            if (!targets.TryGetValue(name, out var reference))
            {
                reference = new AssemblyNameReference(name, new Version(0, 0, 0, 0));
                module.AssemblyReferences.Add(reference);
                targets[name] = reference;
            }
            return reference;
        }
        foreach (TypeReference type in module.GetTypeReferences())
        {
            // A nested type's scope is its declaring type's; only top-level references carry one.
            if (type.DeclaringType != null || type.Scope is not AssemblyNameReference scope || !IsXna(scope.Name))
                continue;
            if (!definedIn.TryGetValue(type.FullName, out string? target))
            {
                missing.Add($"[{scope.Name}]{type.FullName}");
                target = scope.Name.EndsWith(".GamerServices") || scope.Name.EndsWith(".Net") ? "FNA.NetStub" : "FNA";
            }
            moved.Add($"{scope.Name} -> {target}");
            type.Scope = TargetRef(target);
        }
        foreach (AssemblyNameReference reference in xna)
            module.AssemblyReferences.Remove(reference);
        if (fixes.TryGetValue(assembly.Name.Name, out var assemblyFixes))
            foreach (var fix in assemblyFixes)
            {
                string method = fix.Key, why = fix.Value;
                string typeName = method.Substring(0, method.IndexOf("::")), methodName = method.Substring(method.IndexOf("::") + 2);
                MethodDefinition? target = module.GetType(typeName)?.Methods.FirstOrDefault(m => m.Name == methodName);
                if (target == null || !target.HasBody || target.ReturnType.FullName != "System.Void")
                {
                    Console.WriteLine($"{file}: fix not applied, {method} not found as a void method");
                    status = 1;
                    continue;
                }
                target.Body.Instructions.Clear();
                target.Body.Variables.Clear();
                target.Body.ExceptionHandlers.Clear();
                target.Body.GetILProcessor().Append(Instruction.Create(OpCodes.Ret));
                moved.Add($"{method} emptied ({why})");
            }
        module.Attributes &= ~ModuleAttributes.StrongNameSigned;
    }
    if (moved.Count == 0)
    {
        File.Copy(source, dest, true);
        Console.WriteLine($"{file}: unchanged");
        continue;
    }
    assembly.Name.PublicKey = new byte[0];
    assembly.Name.HasPublicKey = false;
    assembly.Write(dest);
    Console.WriteLine($"{file}: {string.Join(", ", moved)}");
    foreach (string type in missing)
        Console.WriteLine($"{file}: not in FNA or FNA.NetStub: {type}");
    if (missing.Count > 0) status = 1;
}
return status;
