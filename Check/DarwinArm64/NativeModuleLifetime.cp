MODULE NativeModuleLifetime;
IMPORT Kernel, Log := DevCompilerLog, State := NativeLifeState;

PROCEDURE Run*;
 VAR state, plugin, old: Kernel.Module; refs, count: INTEGER;
BEGIN
 state := Kernel.ThisMod("NativeLifeState"); ASSERT(state # NIL);
 refs := state.refcnt; old := NIL;
 FOR count := 1 TO 2 DO
  State.events := 0;
  plugin := Kernel.ThisMod("NativeLifePlugin");
  ASSERT((plugin # NIL) & (plugin # old) & (plugin.refcnt = 0));
  ASSERT((State.opened = count) & (state.refcnt = refs + 1));
  ASSERT(Kernel.ThisMod("NativeLifePlugin") = plugin);
  ASSERT(State.opened = count);
  Kernel.UnloadMod(state);
  ASSERT(state.refcnt = refs + 1);
  Kernel.Collect;
  ASSERT((State.closed = count - 1) & (State.finalized = count - 1));
  Kernel.UnloadMod(plugin);
  ASSERT((plugin.refcnt = -1) & (plugin.code = 0) & (plugin.refs = 0));
  ASSERT((State.closed = count) & (State.finalized = count) & (State.events = 12));
  ASSERT(state.refcnt = refs);
  old := plugin
 END;
 Log.String("Module lifetime: dependency guard, CLOSE before finalization, unload and fresh reload OK"); Log.Ln
END Run;

END NativeModuleLifetime.
