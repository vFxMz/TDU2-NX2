// The game's code module, linked into the program (see posix_switch.cpp). Its symbols are
// renamed with a prefix by link_arm.py.
extern "C" {
void tdu2dll__ReXModule_Register();
void tdu2dll__ReXModule_GetImageInfo();

struct RexSwitchModule {
  const char* name;
  void* register_module;
  void* get_image_info;
};
extern const RexSwitchModule rex_switch_modules[] = {
    {"TestDrive2_DLL", reinterpret_cast<void*>(&tdu2dll__ReXModule_Register),
     reinterpret_cast<void*>(&tdu2dll__ReXModule_GetImageInfo)},
    {nullptr, nullptr, nullptr}};
}
