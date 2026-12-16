using System;
using UnityEditor;

public static class ImportPkg
{
    public static void Run()
    {
        string[] args = Environment.GetCommandLineArgs();
        string pkg = args[Array.IndexOf(args, "-pkg") + 1];
        AssetDatabase.importPackageCompleted += n => { UnityEngine.Debug.Log("IMPORT DONE " + n); EditorApplication.Exit(0); };
        AssetDatabase.importPackageFailed += (n, e) => { UnityEngine.Debug.Log("IMPORT FAILED " + e); EditorApplication.Exit(1); };
        AssetDatabase.ImportPackage(pkg, false);
    }
}
