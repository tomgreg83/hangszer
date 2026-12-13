#include <godot_cpp/godot.hpp>

#include "tone_stream.h"

using namespace godot;

static void initialize_synth(ModuleInitializationLevel level) {
	if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(ToneStream);
		GDREGISTER_CLASS(ToneStreamPlayback);
	}
}

extern "C" GDExtensionBool GDE_EXPORT synth_library_init(GDExtensionInterfaceGetProcAddress get_proc_address, GDExtensionClassLibraryPtr library, GDExtensionInitialization *initialization) {
	GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
	init.register_initializer(initialize_synth);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init.init();
}
