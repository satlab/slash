#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <errno.h>
#include <string.h>
#include <wchar.h>

#include <slash/slash.h>

static int return_command_context(struct slash *slash)
{
	int *command_status = slash->context;
	return *command_status;
}

struct output_capture {
	char bytes[256];
	size_t size_bytes;
	size_t flushed_size_bytes;
	unsigned int write_count;
	unsigned int flush_count;
};

static void capture_output_bytes(void *context, const void *bytes, size_t size_bytes)
{
	struct output_capture *capture = context;

	assert_true(size_bytes <= sizeof(capture->bytes) - capture->size_bytes);
	memcpy(capture->bytes + capture->size_bytes, bytes, size_bytes);
	capture->size_bytes += size_bytes;
	capture->write_count++;
}

static void capture_output_flush(void *context)
{
	struct output_capture *capture = context;

	capture->flushed_size_bytes = capture->size_bytes;
	capture->flush_count++;
}

static int print_command_context(struct slash *slash)
{
	int *command_number = slash->context;

	assert_int_equal(slash_printf(slash, "answer %d\n", *command_number), 10);
	return SLASH_SUCCESS;
}

static void slash_test_sink_flushes_prompt_but_not_command_output(void **state)
{
	struct slash slash;
	struct slash_input_state input_state;
	struct output_capture capture = {0};
	char line_buffer[128], history_buffer[128], format_buffer[64];
	char command_line[] = "print";
	int command_number = 42;
	struct slash_command commands[] = {
		{"print", print_command_context, NULL, NULL, 0, &command_number, NULL},
	};
	const char prompt_output[] = "\r\x1b[Kslash> ";
	const char command_output[] = "answer 42\n";

	assert_int_equal(slash_init_with_commands(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer), commands, 1), 0);
	slash_set_output_callbacks(&slash, capture_output_bytes, capture_output_flush, &capture,
				   format_buffer, sizeof(format_buffer));
	slash.file_write = NULL;
	slash_input_begin(&slash, &input_state);
	assert_int_equal(capture.flush_count, 1);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) - 1);
	assert_int_equal(capture.flushed_size_bytes, capture.size_bytes);
	assert_memory_equal(capture.bytes, prompt_output, sizeof(prompt_output) - 1);

	assert_int_equal(slash_execute(&slash, command_line), SLASH_SUCCESS);
	assert_int_equal(capture.flush_count, 1);
	assert_int_equal(capture.flushed_size_bytes, sizeof(prompt_output) - 1);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) + sizeof(command_output) - 2);
	assert_memory_equal(capture.bytes + sizeof(prompt_output) - 1,
			    command_output, sizeof(command_output) - 1);
}

static void slash_test_sink_without_flush_handles_format_buffer_boundaries(void **state)
{
	struct slash slash;
	struct slash_input_state input_state;
	struct output_capture capture = {0};
	char line_buffer[128], history_buffer[128], format_buffer[4];
	const char prompt_output[] = "\r\x1b[Kslash> ";
	unsigned int write_count;

	assert_int_equal(slash_init(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer)), 0);
	slash_set_output_callbacks(&slash, capture_output_bytes, NULL, &capture,
				   format_buffer, sizeof(format_buffer));
	slash.file_write = NULL;
	slash_input_begin(&slash, &input_state);
	assert_int_equal(slash_refresh(&slash), 0);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) - 1);
	assert_memory_equal(capture.bytes, prompt_output, sizeof(prompt_output) - 1);

	assert_int_equal(slash_printf(&slash, "%s", "abc"), 3);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) - 1 + 3);
	assert_memory_equal(capture.bytes + sizeof(prompt_output) - 1, "abc", 3);
	write_count = capture.write_count;
	assert_true(slash_printf(&slash, "%s", "abcd") < 0);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) - 1 + 3);
	assert_int_equal(capture.write_count, write_count);
	assert_true(slash_printf(&slash, "%lc", (wint_t)0xd800) < 0);
	assert_int_equal(capture.size_bytes, sizeof(prompt_output) - 1 + 3);
	assert_int_equal(capture.write_count, write_count);
}

static void slash_test_reinitialization_restores_stream_output(void **state)
{
	struct slash slash;
	struct slash_input_state input_state;
	struct output_capture capture = {0};
	char line_buffer[128], history_buffer[128], format_buffer[16];
	char stream_output[32];
	const char expected_output[] = "42\r\x1b[Kslash> ";
	FILE *stream = tmpfile();

	assert_non_null(stream);
	assert_int_equal(slash_init(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer)), 0);
	slash_set_output_callbacks(&slash, capture_output_bytes, capture_output_flush, &capture,
				   format_buffer, sizeof(format_buffer));
	assert_int_equal(slash_printf(&slash, "sink"), 4);
	assert_int_equal(slash_init_with_commands(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer), NULL, 0), 0);
	slash.file_write = stream;
	assert_int_equal(slash_printf(&slash, "%d", 42), 2);
	slash_input_begin(&slash, &input_state);
	assert_int_equal(fseek(stream, 0, SEEK_SET), 0);
	assert_int_equal(fread(stream_output, 1, sizeof(stream_output), stream),
			 sizeof(expected_output) - 1);
	assert_memory_equal(stream_output, expected_output, sizeof(expected_output) - 1);
	assert_int_equal(capture.size_bytes, 4);
	assert_int_equal(capture.flush_count, 0);
	assert_int_equal(fclose(stream), 0);
}

static void slash_test_empty_initializers_exclude_builtin_commands(void **state)
{
	struct slash slash;
	char line_buffer[128], history_buffer[128];
	char help_line[] = "help";

	assert_int_equal(slash_init_with_commands(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer), NULL, 0), 0);
	assert_int_equal(slash_execute(&slash, help_line), -ENOENT);

	assert_int_equal(slash_init(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer)), 0);
	assert_int_equal(slash_execute(&slash, help_line), -ENOENT);
}

static void slash_test_sessions_and_reinitialization_use_only_bound_catalogs(void **state)
{
	struct slash first_slash, second_slash;
	char first_line[128], first_history[128], second_line[128], second_history[128];
	char first_command_line[] = "group run", second_command_line[] = "second";
	int first_status = 17, second_status = 23;
	struct slash_command first_commands[] = {
		{"group", NULL, NULL, NULL, 0, NULL, NULL},
		{"run", return_command_context, NULL, NULL, 0, &first_status, &first_commands[0]},
	};
	struct slash_command second_commands[] = {
		{"second", return_command_context, NULL, NULL, 0, &second_status, NULL},
	};

	assert_int_equal(slash_init_with_commands(&first_slash, first_line, sizeof(first_line),
			 first_history, sizeof(first_history), first_commands, 2), 0);
	assert_int_equal(slash_init_with_commands(&second_slash, second_line, sizeof(second_line),
			 second_history, sizeof(second_history), second_commands, 1), 0);
	assert_int_equal(slash_execute(&first_slash, first_command_line), first_status);
	assert_int_equal(slash_execute(&first_slash, second_command_line), -ENOENT);
	assert_int_equal(slash_execute(&second_slash, second_command_line), second_status);
	assert_int_equal(slash_execute(&second_slash, first_command_line), -ENOENT);

	assert_int_equal(slash_init_with_commands(&first_slash, first_line, sizeof(first_line),
			 first_history, sizeof(first_history), second_commands, 1), 0);
	assert_int_equal(slash_execute(&first_slash, first_command_line), -ENOENT);
	assert_int_equal(slash_execute(&first_slash, second_command_line), second_status);
}

static void slash_test_completion_uses_bound_catalog(void **state)
{
	struct slash slash;
	struct slash_input_state input_state;
	char line_buffer[128], history_buffer[128];
	char *completed_line = NULL;
	struct slash_command commands[] = {
		{"alpha", NULL, NULL, NULL, 0, NULL, NULL},
	};

	assert_int_equal(slash_init_with_commands(&slash, line_buffer, sizeof(line_buffer),
			 history_buffer, sizeof(history_buffer), commands, 1), 0);
	slash_input_begin(&slash, &input_state);
	assert_int_equal(slash_input_byte(&slash, &input_state, 'a', &completed_line),
			 SLASH_INPUT_PENDING);
	assert_int_equal(slash_input_byte(&slash, &input_state, '\t', &completed_line),
			 SLASH_INPUT_PENDING);
	assert_int_equal(slash_input_byte(&slash, &input_state, '\n', &completed_line),
			 SLASH_INPUT_LINE);
	assert_string_equal(completed_line, "alpha ");
}

int main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(slash_test_empty_initializers_exclude_builtin_commands),
		cmocka_unit_test(slash_test_sessions_and_reinitialization_use_only_bound_catalogs),
		cmocka_unit_test(slash_test_completion_uses_bound_catalog),
		cmocka_unit_test(slash_test_sink_flushes_prompt_but_not_command_output),
		cmocka_unit_test(slash_test_sink_without_flush_handles_format_buffer_boundaries),
		cmocka_unit_test(slash_test_reinitialization_restores_stream_output),
	};

	return cmocka_run_group_tests(tests, NULL, NULL);
}
