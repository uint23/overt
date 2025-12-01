#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void decode_unicode(char *s);
void search(const char *q);
void strip_newline(char *s);
void trim(char* s);

void decode_unicode(char *s)
{
	/* collapse double escapes: \\u.... -> \u.... */
	{
		char tmp[8192];
		int j = 0;

		for (int i = 0; s[i] && j < (int)sizeof(tmp)-1; i++) {
			if (s[i] == '\\' && s[i+1] == '\\' && s[i+2] == 'u') {
				tmp[j++] = '\\';
				tmp[j++] = 'u';
				i += 1; /* skip one slash */
			} else {
				tmp[j++] = s[i];
			}
		}
		tmp[j] = 0;
		strcpy(s, tmp);
	}

	char out[8192];
	int j = 0;

	for (int i = 0; s[i] && j < (int)sizeof(out)-4; ) {
		if (s[i] == '\\' && s[i+1] == 'u') {
			char hex1[5] = { s[i+2], s[i+3], s[i+4], s[i+5], 0 };
			int code1 = strtol(hex1, NULL, 16);

			/* check surrogate paris */
			if (code1 >= 0xD800 && code1 <= 0xDBFF && s[i+6] == '\\' && s[i+7] == 'u') {
				char hex2[5] = { s[i+8], s[i+9], s[i+10], s[i+11], 0 };
				int code2 = strtol(hex2, NULL, 16);

				if (code2 >= 0xDC00 && code2 <= 0xDFFF) {
					int full = 0x10000 + ((code1 - 0xD800) << 10) + (code2 - 0xDC00);

					/* encode to UTF-8 */
					out[j++] = 0xF0 | (full >> 18);
					out[j++] = 0x80 | ((full >> 12) & 0x3F);
					out[j++] = 0x80 | ((full >> 6) & 0x3F);
					out[j++] = 0x80 | (full & 0x3F);

					i += 12; /* skip both \u.... sequences */
					continue;
				}
			}

			/* BMP char */
			if (code1 < 0x80) out[j++] = code1;
			else if (code1 < 0x800) {
				out[j++] = 0xC0 | (code1 >> 6);
				out[j++] = 0x80 | (code1 & 0x3F);
			}
			else {
				out[j++] = 0xE0 | (code1 >> 12);
				out[j++] = 0x80 | ((code1 >> 6) & 0x3F);
				out[j++] = 0x80 | (code1 & 0x3F);
			}
			i += 6;
		}
		else {
			out[j++] = s[i++];
		}
	}

	out[j] = 0;
	strcpy(s, out);
}

void search(const char *q)
{
	char cmd[2048];
	char buf[8192];
	char titles[64][512];
	char urls[64][1024];
	int count = 0;
	int limit = 20;

	/* allow searching more */
	for (;;) {
		snprintf(cmd, sizeof(cmd), "yt-dlp --flat-playlist --dump-json \"ytsearch%d:%s\" 2>/dev/null", limit, q);

		FILE *fp = popen(cmd, "r");
		if (!fp) {
			printf("search failed!\n");
			return;
		}

		count = 0;

		while (fgets(buf, sizeof(buf), fp)) {
			char *title = strstr(buf, "\"title\":");
			char *url = strstr(buf, "\"url\":");
			if (!title || !url)
				continue;

			/* extract title */
			title = strchr(title, ':');
			title++;
			while (*title==' '||*title=='\"')
				title++;

			char *end_title = strchr(title, '"');
			if (!end_title)
				continue;
			*end_title = 0;

			/* extract url */
			url = strchr(url, ':');
			url++;
			while (*url==' '||*url=='\"')
				url++;

			char *end_url = strchr(url, '"');
			if (!end_url)
				continue;
			*end_url = 0;

			/* unescape \/ */
			for (char *u = url; *u; u++) {
				if (u[0] == '\\' && u[1] == '/') {
					memmove(u, u+1, strlen(u));
				}
			}

			decode_unicode(title);

			/* full url logic */
			if (strncmp(url, "http", 4) == 0)
				snprintf(urls[count], sizeof(urls[count]), "%s", url);
			else
				snprintf(urls[count], sizeof(urls[count]), "https://www.youtube.com%s", url);

			snprintf(titles[count], sizeof(titles[count]), "%s", title);

			if (++count >= limit)
				break;
		}

		pclose(fp);

		if (count == 0) {
			printf("No results.\n");
			return;
		}

		printf("\nresults for: '%s' (showing %d)\n\n", q, count);

		for (int i = 0; i < count; i++) {
			printf("%d. %s\n    %s\n\n", i+1, titles[i], urls[i]);
		}

		/* prompt */
		printf("select (1-%d), m for more, or 0 to cancel: ", count);

		char input[32];
		if (!fgets(input, sizeof(input), stdin))
			return;

		strip_newline(input);

		/* more results */
		if (input[0] == 'm' || input[0] == 'M') {
			if (limit >= 60) { /* safety */
				printf("maximum results loaded.\n");
				continue;
			}
			limit += 20;
			continue;
		}

		/* cancel */
		if (input[0] == '0')
			return;

		/* number selection */
		int sel = atoi(input);
		if (sel > 0 && sel <= count) {
			char cmd2[2048];
			snprintf(
				cmd2, sizeof(cmd2), "mpv --cache=yes --cache-secs=30 --demuxer-max-back-bytes=200M \"%s\" 2>/dev/null", urls[sel-1]
			);
			system(cmd2);
			return;
		}

		printf("invalid selection.\n");
	}
}

void strip_newline(char *s)
{
	s[strcspn(s, "\n")] = '\0';
}

void trim(char* s)
{
	char* p = s;
	while (*p && isspace(*p))
		p++;
	if (p != s)
		memmove(s, p, strlen(p)+1);

	size_t len = strlen(s);
	while (len > 0 && isspace(s[len-1]))
		s[--len] = '\0';
}

int main(void)
{
	char line[1024];
	char* cmd;
	char* arg;

	printf("Welcome to Overt!\nType `help` for commands.\n");

	while (printf("\033[32mON\033[0m> "), fgets(line, sizeof(line), stdin)) {
		strip_newline(line);

		cmd = strtok(line, " ");
		if (!cmd)
			continue;

		arg = strtok(NULL, "");
		if (arg)
			trim(arg);

		if (!strcmp(cmd, "help")) {
			printf("search <query>\nwatch <url>\ndownload <url>\nquit\n");
		}
		else if (!strcmp(cmd, "search") && arg) {
			search(arg);
		}
		else if (!strcmp(cmd, "watch") && arg) {
			char wcmd[1024];
			snprintf(
				wcmd, sizeof(wcmd), "mpv --cache=yes --cache-secs=30 --demuxer-max-back-bytes=200M \"%s\" 2>/dev/null", arg
			);
			system(wcmd);
		}
		else if (!strcmp(cmd, "download") && arg) {
			char dcmd[1024];
			snprintf(dcmd, sizeof(dcmd), "yt-dlp \"%s\" 2>/dev/null", arg);
			system(dcmd);
		}
		else if (!strcmp(cmd, "quit")) {
			break;
		}
		else {
			printf("unknown command.\n");
		}
	}
}
