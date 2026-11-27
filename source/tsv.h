/* Reading tab-separated text files, the format of all content data. */
#ifndef TSV_H
#define TSV_H

/* Whole file as one string, without a byte order mark. The caller frees it.
   NULL when the file is missing, empty or larger than 1 MB. */
char *tsv_read(const char *path);
/* Next line that is neither blank nor a # comment, cut out of the buffer in
   place. NULL at the end. */
char *tsv_line(char **cursor);
/* Splits a line at its tabs in place and trims spaces. Returns the number of
   cells, at most max. */
int tsv_cells(char *line, char **cells, int max);

#endif
