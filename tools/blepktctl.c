// SPDX-License-Identifier: GPL-2.0-or-later
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "blepkt_uapi.h"

_Static_assert(sizeof(struct blepkt_job) == 552, "ABI size");
static int parse(const char *s, unsigned long max, __u32 *v)
{
	char *end;
	unsigned long n;
	errno = 0;
	n = strtoul(s, &end, 0);
	if (errno || end == s || *end || n > max || *s == '-')
		return -1;
	*v = n;
	return 0;
}
int main(int argc, char **argv)
{
	struct blepkt_job j = {0};
	int fd, rc;
	size_t n, i;
	if (argc != 6 || (strcmp(argv[2], "tx") && strcmp(argv[2], "rx")) ||
	    parse(argv[3], 39, &j.channel) ||
	    parse(argv[4], 0xffffff, &j.crc_init)) {
		fprintf(stderr, "usage: %s /dev/blepkt0 tx|rx channel seed hexbytes\n", argv[0]);
		return 2;
	}
	j.mode = !strcmp(argv[2], "rx");
	n = strlen(argv[5]);
	if ((n & 1) || n / 2 > BLEPKT_MAX_FRAME)
		return 2;
	for (i = 0; i < n / 2; i++) {
		char b[3] = {argv[5][2*i], argv[5][2*i+1], 0};
		if (strspn(b, "0123456789abcdefABCDEF") != 2)
			return 2;
		j.input[i] = strtoul(b, NULL, 16);
	}
	j.input_len = n / 2;
	fd = open(argv[1], O_RDWR);
	if (fd < 0) {
		perror("open");
		return 1;
	}
	rc = ioctl(fd, BLEPKT_IOC_RUN, &j);
	if (rc < 0) {
		perror("ioctl");
		close(fd);
		return 1;
	}
	close(fd);
	printf("crc=%06x error=%u output=", j.crc, j.error);
	for (i = 0; i < j.output_len; i++)
		printf("%02x", j.output[i]);
	puts("");
	return j.error ? 3 : 0;
}
