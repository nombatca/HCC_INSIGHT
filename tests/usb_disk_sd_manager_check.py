from pathlib import Path


root = Path(__file__).resolve().parents[1]
home_cpp = (root / "components/apps/hcc_home/HCCHome.cpp").read_text(encoding="utf-8")
home_hpp = (root / "components/apps/hcc_home/HCCHome.hpp").read_text(encoding="utf-8")

assert '#include "HCCSdFilesView.hpp"' in home_cpp
assert "QUẢN LÝ TỆP TRÊN BOARD" in home_cpp
assert "HCCSdFilesView::show(app->_screen, onUsbDiskFilesBack, app)" in home_cpp
assert "onUsbDiskFilesClicked" in home_hpp
assert "onUsbDiskFilesBack" in home_hpp
assert "if (st == State::Off) lv_obj_clear_state(_ud_files_btn" in home_cpp
assert "else lv_obj_add_state(_ud_files_btn" in home_cpp

print("PASS: USB DISK board-side SD file manager entry")
