// Where the memory checker writes what it finds. The app and the updater have no console to write it to.
#ifdef _WIN32
extern "C" const char* __asan_default_options() { return "log_path='C:\\MoleCamMemory\\report':exitcode=86"; }
#endif
