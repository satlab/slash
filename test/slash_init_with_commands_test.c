#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <errno.h>

#include <slash/slash.h>

static int return_command_context(struct slash *slash)
{
	int *command_status = slash->context;
	return *command_status;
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
	};

	return cmocka_run_group_tests(tests, NULL, NULL);
}
