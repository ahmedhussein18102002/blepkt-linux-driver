// SPDX-License-Identifier: GPL-2.0-or-later
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <time.h>
#include "blepkt_uapi.h"
#include "ble_bits.h"

static const unsigned char pdu[] = {0,3,0x42,0x4c,0x45};
/* CRC-derived known vector computed from spec PDU + channel 37. */
static const unsigned char frame[] = {0x8d,0xd1,0x15,0xed,0x78,0x8e,0x6c,0x7e};
static void fill(struct blepkt_job *j)
{
	memset(j, 0, sizeof(*j));
	j->channel = 37;
	j->crc_init = 0x555555;
	j->input_len = sizeof(pdu);
	memcpy(j->input, pdu, sizeof(pdu));
}
static void roundtrip(int fd)
{
	struct blepkt_job j;
	fill(&j);
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == 0);
	assert(j.error == 0 && j.crc == 0x945073 && j.output_len == sizeof(frame));
	assert(!memcmp(j.output, frame, sizeof(frame)));
	memcpy(j.input, j.output, j.output_len);
	j.input_len = j.output_len;
	j.mode = BLEPKT_RX;
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == 0);
	assert(j.error == 0 && j.output_len == sizeof(pdu));
	assert(!memcmp(j.output, pdu, sizeof(pdu)));
	j.input[0] ^= 1;
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == 0);
	assert(j.error == BLEPKT_BAD_CRC && !j.output_len);
	for (size_t i = 0; i < sizeof(j.output); i++)
		assert(j.output[i] == 0);
}
static void boundaries(int fd)
{
	static const unsigned lengths[] = {0,1,3,4,31,255,257};
	for (unsigned ch = 0; ch < 40; ch++) {
		for (size_t k = 0; k < sizeof(lengths)/sizeof(lengths[0]); k++) {
			struct blepkt_job j = {0};
			bp_u8 expected[BP_MAX_FRAME], original[BP_MAX_PDU];
			bp_u32 n, crc;
			j.channel = ch;
			j.crc_init = (0x123456u + ch * 917u) & 0xffffff;
			j.input_len = lengths[k];
			for (unsigned i = 0; i < j.input_len; i++)
				original[i] = j.input[i] = (i * 31u + ch) & 255;
			assert(bp_process(BP_ENCODE, ch, j.crc_init, j.input,
					  j.input_len, expected, &n, &crc) == BP_OK);
			assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == 0);
			assert(!j.error && j.crc == crc && j.output_len == n);
			assert(!memcmp(j.output, expected, n));
			memcpy(j.input, j.output, n);
			j.input_len = n;
			j.mode = BLEPKT_RX;
			assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == 0);
			assert(!j.error && j.crc == crc && j.output_len == lengths[k]);
			assert(!memcmp(j.output, original, lengths[k]));
			for (size_t i = j.output_len; i < sizeof(j.output); i++)
				assert(j.output[i] == 0);
		}
	}
}

static void sysfs_action(const char *action)
{
	char name[128];
	int fd;
	snprintf(name, sizeof(name), "/sys/bus/platform/drivers/blepkt/%s", action);
	fd = open(name, O_WRONLY);
	assert(fd >= 0);
	assert(write(fd, "blepkt", 6) == 6);
	close(fd);
}

static void delay(const char *s)
{
	int fd = open("/sys/module/blepkt/parameters/sim_delay_ms", O_WRONLY);
	assert(fd >= 0);
	assert(write(fd, s, strlen(s)) == (ssize_t)strlen(s));
	close(fd);
}
static void interrupted(int sig) { (void)sig; }
int main(int argc, char **argv)
{
	const char *path = argc > 1 ? argv[1] : "/dev/blepkt0";
	int fd = open(path, O_RDWR), status;
	struct blepkt_job j;
	pid_t child;
	assert(fd >= 0);
	roundtrip(fd);
	boundaries(fd);
	fill(&j);
	j.channel = 40;
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == EINVAL);
	fill(&j);
	j.input_len = 258;
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == EINVAL);
	fill(&j);
	j.reserved = 1;
	assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == EINVAL);
	assert(ioctl(fd, 0, &j) == -1 && errno == ENOTTY);
	assert(ioctl(fd, BLEPKT_IOC_RUN, NULL) == -1 && errno == EFAULT);
	child = fork();
	assert(child >= 0);
	if (!child) {
		int other = open(path, O_RDWR);
		assert(other >= 0);
		for (int i = 0; i < 10; i++) roundtrip(other);
		close(other);
		_exit(0);
	}
	for (int i = 0; i < 10; i++) roundtrip(fd);
	assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	if (argc > 2 && !strcmp(argv[2], "sim")) {
		struct sigaction sa = {.sa_handler = interrupted};
		sigemptyset(&sa.sa_mask);
		assert(sigaction(SIGUSR1, &sa, NULL) == 0);
		delay("1000");
		fill(&j);
		assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == ETIMEDOUT);
		child = fork();
		assert(child >= 0);
		if (!child) {
			struct timespec ts = {0, 100000000};
			nanosleep(&ts, NULL);
			kill(getppid(), SIGUSR1);
			_exit(0);
		}
		assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == EINTR);
		assert(waitpid(child, &status, 0) == child);
		delay("5");
		roundtrip(fd);
		sysfs_action("unbind");
		fill(&j);
		assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == ENODEV);
		sysfs_action("bind");
		/* Old fd must not operate the newly bound d, even if name reused. */
		assert(ioctl(fd, BLEPKT_IOC_RUN, &j) == -1 && errno == ENODEV);
		int reopened = open(path, O_RDWR);
		assert(reopened >= 0);
		roundtrip(reopened);
		close(reopened);
	}
	close(fd);
	puts("PASS: ioctl vectors, invalid arguments, concurrent clients and requested recovery tests");
	return 0;
}
