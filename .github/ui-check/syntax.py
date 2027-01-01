"""Checks the plugin sources against the configured build, without building its libraries."""
import json, os, pathlib, shlex, subprocess, sys
build = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2]); out.mkdir(exist_ok=True)
failed = False
PARTS = ("iostouchui", "basictools/kis_tool_fill.cc", "kis_tool_select_contiguous.cc", "KisToolEncloseAndFill.cpp", "kis_selection_options.cc", "selection/kis_selection_actions_panel", "KisSelectionActionsPanelContractTest", "KisTouchDialogStyle", "orchestration/KisApplication.cpp", "KisWelcomePageWidget.cpp", "KisAutoSaveRecoveryDialog.cpp", "autosave_recovery_dialog_test", "kis_floating_message.cpp", "KoDialog.cpp", "KisOpenPane.cpp", "KisStorageCleanup", "KisTouchNewPicture", "kis_document_autosave_files.cpp", "kis_document_files_test", "swap/kis_memory_window.cpp", "swap/kis_swapped_data_store.cpp", "workspace/KisMainWindow.cpp", "workspace/KisView.cpp", "workspace/KisViewManager.cpp", "document/KisDocument.cpp", "kis_custom_image_widget.cc")
moc = subprocess.run(["find", "-L", *[p for p in os.environ.get("CMAKE_PREFIX_PATH", "").split(":") + os.environ["PATH"].split(":") if "qtbase" in p], "-name", "moc", "-type", "f"], capture_output=True, text=True).stdout.split()
if not moc:
    moc = subprocess.run("ls /nix/store/*-qtbase-6*/libexec/moc", shell=True, capture_output=True, text=True).stdout.split()
# The headers that the build would generate from the forms.
uic = pathlib.Path(moc[0]).with_name("uic")
forms = out / "forms"; forms.mkdir(exist_ok=True)
for form in subprocess.run(["git", "ls-files", "*.ui"], capture_output=True, text=True, check=True).stdout.split():
    subprocess.run([str(uic), form, "-o", str(forms / f"ui_{pathlib.Path(form).stem}.h")], check=False, capture_output=True)
for entry in json.loads((build / "compile_commands.json").read_text()):
    source = entry["file"]
    if not any(part in source for part in PARTS) or "autogen" in source:
        continue
    args = [a for a in shlex.split(entry["command"]) if a != "ccache"]
    flags, skip = [], False
    for a in args[1:]:
        if skip: skip = False; continue
        if a in ("-o", "-MF", "-MT"): skip = True; continue
        if a in ("-c", "-MD", source): continue
        flags.append(a)
    includes = []
    it = iter(flags)
    for a in it:
        if a == "-isystem": includes.append("-I" + next(it))
        elif a.startswith(("-I", "-D")): includes.append(a)
    name = pathlib.Path(source)
    work = out / name.stem; work.mkdir(exist_ok=True)
    if f'"{name.stem}.moc"' in name.read_text():
        subprocess.run([moc[0], *includes, source, "-o", str(work / (name.stem + ".moc"))], check=True, cwd=entry["directory"])
    header = name.with_suffix(".h")
    if f'moc_{name.stem}.cpp' in name.read_text() and header.exists():
        subprocess.run([moc[0], *includes, str(header), "-o", str(work / f"moc_{name.stem}.cpp")], check=True, cwd=entry["directory"])
    print("==", name.name, flush=True)
    result = subprocess.run([args[0], *flags, f"-I{work}", f"-I{forms}", "-fsyntax-only", "-Wall", "-Wextra", source], cwd=entry["directory"])
    failed |= result.returncode != 0
sys.exit(failed)
