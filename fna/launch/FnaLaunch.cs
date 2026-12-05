// FnaLaunch: the AppDomain manager fna-launch hosts. Run (called by fna-launch through COM) relinks the
// game's own assemblies that reference Microsoft's XNA to FNA in memory, hands those images to
// fna-launch's assembly store, and runs the game's exe by name in an AppDomain rooted at its folder.
// No file is written: the install stays as Steam left it.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Xml;
using Mono.Cecil;

namespace FnaLaunch
{
    [ComVisible(true), Guid("4f4e4146-2d6c-6175-6e63-680000000001"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    public interface IFnaLaunch
    {
        int Run([MarshalAs(UnmanagedType.LPWStr)] string arg);
    }

    // FNA_LAUNCH_DEBUG: logs the game's command line and every assembly its domain loads.
    public class LoadLog : MarshalByRefObject
    {
        public void Install()
        {
            Console.Error.WriteLine("fna-launch: command line " + Environment.CommandLine + ", working directory " +
                Environment.CurrentDirectory);
            AppDomain.CurrentDomain.AssemblyLoad += (s, e) =>
            {
                Assembly a = e.LoadedAssembly;
                if (a.GlobalAssemblyCache) return;
                Console.Error.WriteLine("fna-launch: loaded " + a.FullName +
                    (a.Location.Length > 0 ? " from " + a.Location : " (relinked in memory or FNA)"));
            };
        }
    }

    static class Relinker
    {
        static bool IsXna(string name) => name == "Microsoft.Xna.Framework" || name.StartsWith("Microsoft.Xna.Framework.");

        // Each top-level .exe and .dll in dir that references XNA, with every type it takes from an XNA
        // assembly taken from the FNA assembly that defines it (FNA keeps XNA's namespaces and names):
        // FNA.dll, or FNA.NetStub.dll for XNA's Xbox Live types. Strong-name signatures are dropped.
        public static List<KeyValuePair<string, byte[]>> Relink(string fnaDir, string dir)
        {
            var definedIn = new Dictionary<string, string>();
            foreach (string name in new[] { "FNA", "FNA.NetStub" })
            {
                using (var fna = AssemblyDefinition.ReadAssembly(Path.Combine(fnaDir, name + ".dll")))
                {
                    foreach (TypeDefinition type in fna.MainModule.GetTypes())
                        if ((type.IsPublic || type.IsNestedPublic) && !definedIn.ContainsKey(type.FullName))
                            definedIn[type.FullName] = name;
                    foreach (ExportedType forwarded in fna.MainModule.ExportedTypes)
                        if (!definedIn.ContainsKey(forwarded.FullName))
                            definedIn[forwarded.FullName] = name;
                }
            }
            var result = new List<KeyValuePair<string, byte[]>>();
            var resolver = new DefaultAssemblyResolver();
            resolver.AddSearchDirectory(dir);
            foreach (string file in Directory.GetFiles(dir, "*.exe").Concat(Directory.GetFiles(dir, "*.dll")))
            {
                AssemblyDefinition assembly;
                try
                {
                    assembly = AssemblyDefinition.ReadAssembly(file, new ReaderParameters { AssemblyResolver = resolver, InMemory = true });
                }
                catch (BadImageFormatException)
                {
                    continue; // a native DLL
                }
                using (assembly)
                {
                    bool changed = false;
                    foreach (ModuleDefinition module in assembly.Modules)
                    {
                        var xna = module.AssemblyReferences.Where(r => IsXna(r.Name)).ToList();
                        if (xna.Count == 0) continue;
                        var targets = new Dictionary<string, AssemblyNameReference>();
                        foreach (TypeReference type in module.GetTypeReferences())
                        {
                            // A nested type's scope is its declaring type's; only top-level references carry one.
                            if (type.DeclaringType != null || !(type.Scope is AssemblyNameReference scope) || !IsXna(scope.Name))
                                continue;
                            string target;
                            if (!definedIn.TryGetValue(type.FullName, out target))
                            {
                                Console.Error.WriteLine("fna-launch: " + Path.GetFileName(file) + " uses [" + scope.Name + "]" +
                                    type.FullName + ", which FNA doesn't have");
                                target = scope.Name.EndsWith(".GamerServices") || scope.Name.EndsWith(".Net") ? "FNA.NetStub" : "FNA";
                            }
                            AssemblyNameReference reference;
                            if (!targets.TryGetValue(target, out reference))
                            {
                                reference = new AssemblyNameReference(target, new Version(0, 0, 0, 0));
                                module.AssemblyReferences.Add(reference);
                                targets[target] = reference;
                            }
                            type.Scope = reference;
                        }
                        foreach (AssemblyNameReference reference in xna)
                            module.AssemblyReferences.Remove(reference);
                        module.Attributes &= ~ModuleAttributes.StrongNameSigned;
                        changed = true;
                    }
                    if (!changed) continue;
                    assembly.Name.PublicKey = new byte[0];
                    assembly.Name.HasPublicKey = false;
                    var image = new MemoryStream();
                    assembly.Write(image);
                    result.Add(new KeyValuePair<string, byte[]>(assembly.Name.Name, image.ToArray()));
                }
            }
            return result;
        }
    }

    [ComVisible(true), ClassInterface(ClassInterfaceType.None)]
    public class Manager : AppDomainManager, IFnaLaunch
    {
        [UnmanagedFunctionPointer(CallingConvention.StdCall, CharSet = CharSet.Unicode)]
        delegate void RegisterImage(string name, byte[] data, int size);

        public override void InitializeNewDomain(AppDomainSetup appDomainInfo)
        {
            InitializationFlags = AppDomainManagerInitializationOptions.RegisterWithHost;
        }

        // arg, one per line: the address of fna-launch's register_image, FNA's folder, the game's exe,
        // then the game's arguments.
        public int Run(string arg)
        {
            try
            {
                return RunGame(arg);
            }
            catch (Exception e)
            {
                Console.Error.WriteLine("fna-launch: " + e);
                return 3;
            }
        }

        static int RunGame(string arg)
        {
            string[] parts = arg.Split('\n');
            var register = (RegisterImage)Marshal.GetDelegateForFunctionPointer(
                new IntPtr(long.Parse(parts[0])), typeof(RegisterImage));
            string fnaDir = parts[1], game = parts[2], dir = Path.GetDirectoryName(game);
            string[] args = parts.Skip(3).ToArray();
            foreach (var image in Relinker.Relink(fnaDir, dir))
                register(image.Key, image.Value, image.Value.Length);

            var setup = new AppDomainSetup { ApplicationBase = dir, ConfigurationFile = game + ".config" };
            setup.SetConfigurationBytes(GameConfig(game));
            AppDomain domain = AppDomain.CreateDomain(Path.GetFileNameWithoutExtension(game), null, setup);
            if (Environment.GetEnvironmentVariable("FNA_LAUNCH_DEBUG") != null)
                ((LoadLog)domain.CreateInstanceAndUnwrap(typeof(LoadLog).Assembly.FullName, typeof(LoadLog).FullName)).Install();
            // By name, so .NET binds it as usual: the relinked image from fna-launch's store when the exe
            // uses XNA, else the file. Assembly.GetEntryAssembly() is the game's exe.
            return domain.ExecuteAssemblyByName(AssemblyName.GetAssemblyName(game), args);
        }

        // The game's own config with <loadFromRemoteSources enabled="true"/> added, given from memory.
        static byte[] GameConfig(string game)
        {
            var config = new XmlDocument();
            if (File.Exists(game + ".config")) config.Load(game + ".config");
            else config.LoadXml("<configuration/>");
            XmlElement runtime = config.DocumentElement["runtime"] ??
                (XmlElement)config.DocumentElement.AppendChild(config.CreateElement("runtime"));
            if (runtime["loadFromRemoteSources"] == null)
            {
                XmlElement remote = config.CreateElement("loadFromRemoteSources");
                remote.SetAttribute("enabled", "true");
                runtime.AppendChild(remote);
            }
            var bytes = new MemoryStream();
            config.Save(bytes);
            return bytes.ToArray();
        }
    }
}
