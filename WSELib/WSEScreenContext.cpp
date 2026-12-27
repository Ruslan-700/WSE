#include "WSEScreenContext.h"

#include <Windows.h>
#include "WSE.h"


void WSEScreenContext::OnEvent(WSEContext *sender, WSEEvent evt, void *data)
{
#if defined WARBAND
	switch (evt)
	{
	case OnFrame:
		if (WSE->SettingsIni.Bool("messages", "fix_notification_messages", true))
			warband->window_manager.message_render_queue_cur_y = 0;
		break;
	}
#endif
}

void WSEScreenContext::Message(unsigned int color, std::string format, ...)
{
	char buffer[1024];
	va_list ap;
	
	va_start(ap, format);

	// One short of the buffer: the dedicated server puts a line break after it.
	_vsnprintf_s(buffer, sizeof(buffer) - 1, _TRUNCATE, format.c_str(), ap);

	va_end(ap);

#if defined WARBAND
	warband->window_manager.display_message(buffer, color, false);
#elif defined WARBAND_DEDICATED
	DWORD chars_written = strlen(buffer);

	buffer[chars_written++] = '\n';
	buffer[chars_written] = '\0';

	DWORD dummy;

	WriteConsole(GetStdHandle(STD_OUTPUT_HANDLE), buffer, chars_written, &dummy, nullptr);
#endif
}
