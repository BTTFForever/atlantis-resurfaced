// Creates functions at the recompiler's entry points, then writes one decompiled .c per function.
// Args: seeds file (hex address per line), output folder.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import java.io.*; import java.nio.file.*; import java.util.*;
import java.util.concurrent.*;
public class ExportFunctions extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs(); File out = new File(a[1]); out.mkdirs(); int made = 0;
    for (String l : Files.readAllLines(Paths.get(a[0]))) {
      l = l.split("[#;,\\s]")[0].trim(); if (l.isEmpty()) continue;
      Address ad = toAddr(Long.parseLong(l.replaceFirst("^0[xX]", ""), 16));
      if (getFunctionAt(ad) == null) { disassemble(ad); if (createFunction(ad, null) != null) made++; }
    }
    analyzeChanges(currentProgram);
    List<Function> fs = new ArrayList<>(); for (Function f : currentProgram.getFunctionManager().getFunctions(true)) fs.add(f);
    ConcurrentLinkedQueue<Function> q = new ConcurrentLinkedQueue<>(fs); int[] bad = {0};
    List<Thread> ts = new ArrayList<>();
    for (int t = 0; t < 4; t++) { Thread th = new Thread(() -> {
      DecompInterface d = new DecompInterface(); d.openProgram(currentProgram); Function f;
      while ((f = q.poll()) != null) try {
        DecompileResults r = d.decompileFunction(f, 60, monitor);
        if (r.getDecompiledFunction() == null) { synchronized (bad) { bad[0]++; } continue; }
        Files.writeString(new File(out, f.getEntryPoint() + ".c").toPath(), r.getDecompiledFunction().getC());
      } catch (IOException e) { throw new RuntimeException(e); }
      d.dispose(); }); th.start(); ts.add(th); }
    for (Thread th : ts) th.join();
    println("functions " + fs.size() + " added " + made + " failed " + bad[0]);
  }
}
