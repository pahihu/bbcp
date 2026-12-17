#!/usr/bin/env python3
"""Exercise the actual shared menu lookup/label scan with a native amd64 compiler.

Usage: python3 check-menu-navigation.py /path/to/linux-amd64-build
Only ExecActive (GUI side effects) and module initialization are replaced in
the temporary module. The real mnemonic dispatch is exercised through a
recording Views.MsgHook; use a build containing the patched Views module.
"""
from pathlib import Path
from runpy import run_path
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[2]
read = run_path(str(repo / "Dev/Arm64/export-foundation.py"))["read"]
source = read(repo / "Std/Mod/Menus.odc").replace("\ufffc", "")
source = source.replace("MODULE StdMenus;", "MODULE StdMenuRegression;", 1)
source = source.replace("END StdMenus.", "END StdMenuRegression.", 1)
source = source.replace("\tTYPE\n", """\tTYPE
        TestMatcher = RECORD (StdMenuTool.ShortcutMatcher)
            code: INTEGER; mod: SET
        END;

""", 1)
# Insert the hook after Model has been declared.
source = source.replace("\t\tView = POINTER TO RECORD", """        TestHook = POINTER TO RECORD (Views.MsgHook)
            seen: INTEGER; expected: Model
        END;

\t\tView = POINTER TO RECORD""", 1)
a = source.index("\tPROCEDURE ExecActive (")
b = source.index("\tEND ExecActive;", a) + len("\tEND ExecActive;")
source = source[:a] + """    PROCEDURE ExecActive (v: View);
    BEGIN executeItem := v.focus
    END ExecActive;""" + source[b:]
a = source.rindex("\nBEGIN\n")
source = source[:a] + """
    PROCEDURE (VAR m: TestMatcher) Match (it: StdDialog.Item; code: INTEGER; mod: SET): BOOLEAN;
    BEGIN RETURN (m.code = code) & (m.mod = mod)
    END Match;

    PROCEDURE (h: TestHook) RestoreDomain (domain: Stores.Domain);
    BEGIN END RestoreDomain;

    PROCEDURE (h: TestHook) Omnicast (VAR msg: ANYREC);
    BEGIN
        WITH msg: DropMenuMsg DO
            ASSERT(msg.view = NIL, 113);
            ASSERT(msg.menu = h.expected, 114);
            ASSERT(dropReq.menu = NIL, 115);
            INC(h.seen)
        ELSE HALT(116)
        END
    END Omnicast;

    PROCEDURE NewTestItem (IN label: ARRAY OF CHAR; next: Item): Item;
        VAR it: Item;
    BEGIN
        NEW(it); StdDialog.AddItem(it, label, "", "", "");
        it.next := next; RETURN it
    END NewTestItem;

    PROCEDURE Run*;
        VAR f, e, i, d, h, a, t, empty: Model; v: View; hook: TestHook; exit, disabled, separator, hiddenItem,
            failedItem, first: Item; r: StdDialog.Item; m: TestMatcher; n, j: INTEGER;
            labels: ARRAY 7 OF CHAR; menus: ARRAY 7 OF Model;
    BEGIN
        NEW(dir); NEW(dropReq.item); NEW(param); NEW(hook); Views.SetMsgHook(hook);
        ASSERT(NextActivatable(NIL) = NIL, 100);
        exit := NewTestItem("E&xit", NIL);
        failedItem := NewTestItem("&X failed", exit); failedItem.failed := TRUE;
        hiddenItem := NewTestItem("&X hidden", failedItem); hiddenItem.par.label := hidden;
        separator := NewTestItem("", hiddenItem);
        disabled := NewTestItem("&X disabled", separator); disabled.par.disabled := TRUE;
        first := NewTestItem("&Close", disabled);
        ASSERT(NextActivatable(disabled) = exit, 101);
        ASSERT(NextActivatable(exit.next) = NIL, 102);
        ASSERT(NextActivatable(NewTestItem("", NIL)) = NIL, 111);

        NEW(f); f.label := "&File"; f.first := first;
        NEW(e); e.label := "&Edit";
        NEW(i); i.label := "&Insert";
        NEW(d); d.label := "&Dev";
        NEW(h); h.label := "&Help";
        NEW(a); a.label := "&Attributes"; NEW(t); t.label := "&Tools";
        NEW(empty); empty.label := "Empty";
        main := empty; empty.link := h; h.link := f; f.link := e; e.link := a; a.link := i; i.link := d; d.link := t;
        labels[0] := "H"; labels[1] := "F"; labels[2] := "E";
        labels[3] := "A"; labels[4] := "I"; labels[5] := "D"; labels[6] := "T";
        menus[0] := h; menus[1] := f; menus[2] := e; menus[3] := a; menus[4] := i; menus[5] := d; menus[6] := t;

        NEW(v); v.menu := f;
        FOR n := 0 TO 199 DO
            FOR j := 0 TO 6 DO
                m.code := ORD(labels[j]); m.mod := {Controllers.pick};
                r := dir.FirstMatch(m);
                ASSERT(r = dropReq.item, 103); ASSERT(dropReq.menu = menus[j], 104);
                hook.expected := menus[j]; dir.Execute(r);
                ASSERT(hook.seen = 7 * n + j + 1, 117)
            END;
            executeItem := NIL; HandleLabelShortcut(v, "x");
            ASSERT(executeItem = exit, 105);
            executeItem := NIL; HandleLabelShortcut(v, "X");
            ASSERT(executeItem = exit, 106);
            executeItem := NIL; HandleLabelShortcut(v, "q");
            ASSERT(executeItem = NIL, 107);
            v.menu := e; HandleLabelShortcut(v, "x");
            ASSERT(executeItem = NIL, 108); v.menu := f;
            IF n MOD 10 = 0 THEN Kernel.Collect END
        END;
        exit.code := ORD("X"); exit.mod := {Controllers.modify};
        m.code := ORD("X"); m.mod := {Controllers.modify};
        r := dir.FirstMatch(m); ASSERT(r = exit, 112);
        m.code := ORD("Q"); m.mod := {Controllers.pick}; r := dir.FirstMatch(m);
        ASSERT((r = NIL) & (dropReq.menu = NIL), 109);
        DropMenu; ASSERT(hook.seen = 1400, 118);
        main := NIL; r := dir.FirstMatch(m);
        ASSERT(r = NIL, 110);
        Dialog.ShowMsg("Menu navigation regression passed")
    END Run;

END StdMenuRegression.
"""
# The console compiler reads single-byte source; only non-ASCII characters
# in comments or the unused font defaults need transliteration.
source = source.encode("ascii", "replace").decode("ascii")
build = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    Path(tmp, "StdMenuRegression.cp").write_text(source)
    result = subprocess.run(
        [str(build / "run-BlackBoxInterp")], cwd=tmp, text=True,
        input="ConsCompiler.Compile('', 'StdMenuRegression.cp')\n"
              "StdMenuRegression.Run\nKernel.Quit(0)\n",
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60,
    )
    print(result.stdout, end="")
    assert result.returncode == 0
    assert "Menu navigation regression passed" in result.stdout
    assert not any(bad in result.stdout for bad in (
        "TRAP REPORT", "error detected", "errors detected", "command error:", "file not found:"
    ))
