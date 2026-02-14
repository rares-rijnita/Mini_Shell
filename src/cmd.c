// SPDX-License-Identifier: BSD-3-Clause

#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <fcntl.h>
#include <unistd.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmd.h"
#include "utils.h"

#define READ 0
#define WRITE 1

#define NULL_POINTER 69

static bool shell_cd(simple_command_t *s)
{
	int cp0 = dup(STDIN_FILENO);
	int cp1 = dup(STDOUT_FILENO);
	int cp2 = dup(STDERR_FILENO);

	char *str0 = NULL, *str1 = NULL, *str2 = NULL;
	int fd0 = -1, fd1 = -1, fd2 = -1;

	if (s->in != NULL) {
		str0 = get_word(s->in);
		fd0 = open(str0, O_RDONLY, 0777);
		dup2(fd0, STDIN_FILENO);
	}
	if (s->out != NULL) {
		str1 = get_word(s->out);
		fd1 = open(str1, O_WRONLY | O_CREAT, 0777);
		dup2(fd1, STDOUT_FILENO);
	}
	if (s->err != NULL) {
		str2 = get_word(s->err);
		fd2 = open(str2, O_WRONLY | O_CREAT, 0777);
		dup2(fd2, STDERR_FILENO);
	}

	word_t *dir = s->params;

	if (dir == NULL || dir->string == NULL) {
		dup2(cp0, STDIN_FILENO);
		dup2(cp1, STDOUT_FILENO);
		dup2(cp2, STDERR_FILENO);

		if (fd0 != -1)
			close(fd0);
		if (fd1 != -1)
			close(fd1);
		if (fd2 != -1)
			close(fd2);
		close(cp0);
		close(cp1);
		close(cp2);

		free(str0);
		free(str1);
		free(str2);

		return false;
	}

	if (dir->next_word != NULL) {
		fprintf(stderr, "too many arguments\n");

		dup2(cp0, STDIN_FILENO);
		dup2(cp1, STDOUT_FILENO);
		dup2(cp2, STDERR_FILENO);

		if (fd0 != -1)
			close(fd0);
		if (fd1 != -1)
			close(fd1);
		if (fd2 != -1)
			close(fd2);
		close(cp0);
		close(cp1);
		close(cp2);

		free(str0);
		free(str1);
		free(str2);

		return true;
	}

	// https://www.geeksforgeeks.org/linux-unix/chdir-in-c-language-with-examples/
	char *path = get_word(dir);
	int ret = chdir(path);

	free(path);

	if (ret == 0) {
		dup2(cp0, STDIN_FILENO);
		dup2(cp1, STDOUT_FILENO);
		dup2(cp2, STDERR_FILENO);

		if (fd0 != -1)
			close(fd0);
		if (fd1 != -1)
			close(fd1);
		if (fd2 != -1)
			close(fd2);
		close(cp0);
		close(cp1);
		close(cp2);

		free(str0);
		free(str1);
		free(str2);

		return false;
	}

	fprintf(stderr, "no such file or directory\n");
	dup2(cp0, STDIN_FILENO);
	dup2(cp1, STDOUT_FILENO);
	dup2(cp2, STDERR_FILENO);

	if (fd0 != -1)
		close(fd0);
	if (fd1 != -1)
		close(fd1);
	if (fd2 != -1)
		close(fd2);
	close(cp0);
	close(cp1);
	close(cp2);

	free(str0);
	free(str1);
	free(str2);
	return true;
}

static int shell_exit(void) { return SHELL_EXIT; }

static bool shell_pwd(simple_command_t *s)
{
	// https://stackoverflow.com/questions/298510/how-to-get-the-current-directory-in-a-c-program

	int cp0 = dup(STDIN_FILENO);
	int cp1 = dup(STDOUT_FILENO);
	int cp2 = dup(STDERR_FILENO);

	char *str0 = NULL, *str1 = NULL, *str2 = NULL;
	int fd0 = -1, fd1 = -1, fd2 = -1;

	if (s->in != NULL) {
		str0 = get_word(s->in);
		fd0 = open(str0, O_RDONLY, 0777);
		dup2(fd0, STDIN_FILENO);
	}
	if (s->out != NULL) {
		str1 = get_word(s->out);
		fd1 = open(str1, O_WRONLY | O_CREAT, 0777);
		dup2(fd1, STDOUT_FILENO);
	}
	if (s->err != NULL) {
		str2 = get_word(s->err);
		fd2 = open(str2, O_WRONLY | O_CREAT, 0777);
		dup2(fd2, STDERR_FILENO);
	}

	char *buffer = getcwd(NULL, 0);

	printf("%s\n", buffer);
	free(buffer);

	dup2(cp0, STDIN_FILENO);
	dup2(cp1, STDOUT_FILENO);
	dup2(cp2, STDERR_FILENO);

	if (fd0 != -1)
		close(fd0);
	if (fd1 != -1)
		close(fd1);
	if (fd2 != -1)
		close(fd2);
	close(cp0);
	close(cp1);
	close(cp2);

	free(str0);
	free(str1);
	free(str2);

	return true;
}

static bool shell_set_var(simple_command_t *s)
{
	// https://c-for-dummies.com/blog/?p=6245
	// int setenv(const char *name, const char *value, int overwrite);
	// folosim getword pentru ca face singur expandarea variabilelor
	char *buf = get_word(s->verb);
	// printf("%s\n" , buf );
	char var[256];
	char val[256];

	int k = 0;

	for (int i = 0; buf[i] != '='; i++)
		var[i] = buf[k++];
	var[k] = '\0';
	k++;
	for (int i = 0; buf[i] != '\0'; i++)
		val[i] = buf[k++];
	val[k] = '\0';

	setenv(var, val, 1);

	return 0;
}

static int parse_simple(simple_command_t *s, int level, command_t *father)
{
	if (s == NULL)
		return NULL_POINTER;

	char *comm = get_word(s->verb);

	if (strcmp(comm, "exit") == 0) {
		free(comm);
		return shell_exit();
	}
	if (strcmp(comm, "quit") == 0) {
		free(comm);
		return shell_exit();
	}
	if (strcmp(comm, "cd") == 0) {
		free(comm);
		return shell_cd(s);
	}
	if (strcmp(comm, "pwd") == 0) {
		free(comm);
		return shell_pwd(s);
	}
	if (strstr(comm, "=") != 0) {
		free(comm);
		return shell_set_var(s);
	}

	int status;
	int pid = fork();

	// char *const argv[] = {"ls","-a", NULL};
	// execvp("ls" , argv);

	if (pid == 0) {
		int size = 0;
		char **argv = get_argv(s, &size);

		char *str0 = NULL, *str1 = NULL, *str2 = NULL;
		int fd0 = -1, fd1 = -1, fd2 = -1;

		if (s->in != NULL) {
			str0 = get_word(s->in);
			fd0 = open(str0, O_RDONLY, 0777);
			dup2(fd0, STDIN_FILENO);
		}

		if (s->err == s->out && s->out != NULL) {
			str1 = get_word(s->out);
			str2 = get_word(s->err);
			int flag = O_WRONLY | O_CREAT | O_TRUNC;

			if (s->io_flags == IO_OUT_APPEND)
				flag = flag | O_APPEND;
			fd1 = open(str1, flag, 0777);
			dup2(fd1, STDOUT_FILENO);
			dup2(fd1, STDERR_FILENO);
			execvp(comm, argv);
			fprintf(stderr, "Execution failed for '%s'\n", argv[0]);
			exit(69);
		}
		if (s->out != NULL) {
			str1 = get_word(s->out);
			int flag = O_WRONLY | O_CREAT | O_TRUNC;

			if (s->io_flags & IO_OUT_APPEND)
				flag = O_WRONLY | O_CREAT | O_APPEND;
			fd1 = open(str1, flag, 0777);
			dup2(fd1, STDOUT_FILENO);
		}
		if (s->err != NULL) {
			str2 = get_word(s->err);
			int flag = O_WRONLY | O_CREAT | O_TRUNC;

			if (s->io_flags & IO_ERR_APPEND)
				flag = O_WRONLY | O_CREAT | O_APPEND;
			fd2 = open(str2, flag, 0777);
			dup2(fd2, STDERR_FILENO);
		}
		execvp(comm, argv);
		fprintf(stderr, "Execution failed for '%s'\n", argv[0]);
		exit(69);
	} else {
		wait(&status);
		return WEXITSTATUS(status);
	}
	return 1;
}

static bool run_in_parallel(command_t *cmd1, command_t *cmd2, int level,
							command_t *father)
{
	int ret;
	int pid = fork();

	if (pid == 0) {
		ret = parse_command(cmd2, level, father);
		exit(ret);
	} else {
		ret = parse_command(cmd1, level, father);
		wait(NULL);
		return 0;
	}
	return true;
}

static bool run_on_pipe(command_t *cmd1, command_t *cmd2, int level,
						command_t *father)
{
	int fd[2];

	pipe(fd);
	// fd[0] - read
	// fd[1] - write

	// o mica observatie, aparent fd din pipe trebuie inchise neaparat
	int pid = fork();

	if (pid == 0) {
		close(fd[0]);
		dup2(fd[1], STDOUT_FILENO);
		int ret = parse_command(cmd1, level, father);

		close(fd[1]);
		exit(ret);
	} else {
		int cp = dup(STDIN_FILENO);

		close(fd[1]);
		dup2(fd[0], STDIN_FILENO);
		int ret = parse_command(cmd2, level, father);

		wait(NULL);
		close(fd[0]);
		dup2(cp, STDIN_FILENO);
		close(cp);
		return ret;
	}
}

int parse_command(command_t *c, int level, command_t *father)
{
	if (c == NULL) {
		fprintf(stderr, "c is NULL");
		return NULL_POINTER;
	}

	if (c->op == OP_NONE)
		return parse_simple(c->scmd, level, father);

	int ret;

	switch (c->op) {
	case OP_SEQUENTIAL:

		ret = parse_command(c->cmd1, level, father);
		if (ret == SHELL_EXIT)
			return SHELL_EXIT;

		ret = parse_command(c->cmd2, level, father);
		if (ret == SHELL_EXIT)
			return SHELL_EXIT;

		break;

	case OP_PARALLEL:

		ret = run_in_parallel(c->cmd1, c->cmd2, level, father);

		break;

	case OP_CONDITIONAL_NZERO:

		ret = parse_command(c->cmd1, level, father);
		if (ret != 0)
			ret = parse_command(c->cmd2, level, father);

		break;

	case OP_CONDITIONAL_ZERO:

		ret = parse_command(c->cmd1, level, father);
		if (ret == 0)
			ret = parse_command(c->cmd2, level, father);

		break;

	case OP_PIPE:

		ret = run_on_pipe(c->cmd1, c->cmd2, level, father);

		break;

	default:
		return SHELL_EXIT;
	}

	return ret;
}
