// Headless check of the plug-in: loads it the way a DAW does, sends notes and measures the sound.
#include <clap/clap.h>
#include <dlfcn.h>

#include <cmath>
#include <cstdio>
#include <vector>

static int failed = 0;
static void expect(const char *name, bool ok, double value) {
	std::printf("%s  %s   %.3f\n", ok ? "PASS" : "FAIL", name, value);
	failed += ok ? 0 : 1;
}

static std::vector<clap_event_note_t> events;
static uint32_t event_count(const clap_input_events_t *) { return events.size(); }
static const clap_event_header_t *event_get(const clap_input_events_t *, uint32_t i) { return &events[i].header; }

static void add(uint16_t type, int key, uint32_t time) {
	clap_event_note_t e = {};
	e.header = { sizeof(e), time, CLAP_CORE_EVENT_SPACE_ID, type, 0 };
	e.note_id = -1;
	e.key = static_cast<int16_t>(key);
	e.velocity = 1.0;
	events.push_back(e);
}

static const int RATE = 48000;

static std::vector<float> run(const clap_plugin_t *plugin, int frames) {
	std::vector<float> left(frames), right(frames);
	float *channels[2] = { left.data(), right.data() };
	clap_audio_buffer_t out = {};
	out.data32 = channels;
	out.channel_count = 2;
	clap_input_events_t in = { nullptr, event_count, event_get };
	clap_process_t block = {};
	block.frames_count = frames;
	block.audio_outputs = &out;
	block.audio_outputs_count = 1;
	block.in_events = &in;
	plugin->process(plugin, &block);
	events.clear();
	return left;
}

static float peak(const std::vector<float> &s, int from, int to) {
	float p = 0;
	for (int i = from; i < to; i++) {
		p = std::fmax(p, std::fabs(s[i]));
	}
	return p;
}

static double pitch(const std::vector<float> &s) {
	int first = -1, last = -1, cycles = -1;
	for (size_t i = 1; i < s.size(); i++) {
		if (s[i - 1] <= 0 && s[i] > 0) {
			if (first < 0) {
				first = i;
			}
			last = i;
			cycles++;
		}
	}
	return cycles > 0 ? cycles * double(RATE) / (last - first) : 0;
}

int main(int argc, char **argv) {
	void *library = dlopen(argc > 1 ? argv[1] : "", RTLD_NOW);
	if (!library) {
		std::printf("FAIL  could not load: %s\n", dlerror());
		return 1;
	}
	const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(library, "clap_entry"));
	entry->init(argv[1]);
	const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
	clap_host_t host = {};
	host.clap_version = CLAP_VERSION_INIT;
	const clap_plugin_t *plugin = factory->create_plugin(factory, &host, factory->get_plugin_descriptor(factory, 0)->id);
	expect("the plug-in can be created", plugin && plugin->init(plugin) && plugin->activate(plugin, RATE, 1, RATE) && plugin->start_processing(plugin), 1);

	const auto *audio = static_cast<const clap_plugin_audio_ports_t *>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS));
	const auto *notes = static_cast<const clap_plugin_note_ports_t *>(plugin->get_extension(plugin, CLAP_EXT_NOTE_PORTS));
	expect("it has one audio output and one note input", audio && notes && audio->count(plugin, false) == 1 && notes->count(plugin, true) == 1, 1);

	expect("silent with no notes", peak(run(plugin, RATE / 4), 0, RATE / 4) == 0, 0);

	add(CLAP_EVENT_NOTE_ON, 69, 1000);
	std::vector<float> s = run(plugin, RATE);
	expect("silent before the note's exact start", peak(s, 0, 1000) == 0, peak(s, 0, 1000));
	expect("A4 sounds", peak(s, 2000, RATE) > 0.2, peak(s, 2000, RATE));
	expect("A4 is 440 Hz", std::fabs(pitch(s) - 440.0) < 0.5, pitch(s));

	add(CLAP_EVENT_NOTE_OFF, 69, 0);
	s = run(plugin, RATE / 4);
	expect("silent after the note is let go", peak(s, RATE / 10, RATE / 4) == 0, peak(s, RATE / 10, RATE / 4));

	add(CLAP_EVENT_NOTE_ON, 60, 0);
	s = run(plugin, RATE);
	expect("middle C is 261.63 Hz", std::fabs(pitch(s) - 261.63) < 0.5, pitch(s));
	add(CLAP_EVENT_NOTE_ON, 67, 0);
	s = run(plugin, RATE);
	expect("two notes sound together", peak(s, 1000, RATE) > 0.4, peak(s, 1000, RATE));
	add(CLAP_EVENT_NOTE_OFF, 60, 0);
	s = run(plugin, RATE);
	expect("letting one go leaves the other", std::fabs(pitch(std::vector<float>(s.begin() + 1000, s.end())) - 392.0) < 0.5, pitch(std::vector<float>(s.begin() + 1000, s.end())));

	plugin->stop_processing(plugin);
	plugin->deactivate(plugin);
	plugin->destroy(plugin);
	entry->deinit();
	dlclose(library);
	std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
	return failed ? 1 : 0;
}
