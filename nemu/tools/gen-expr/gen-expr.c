/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <string.h>

#include <unistd.h>

static void gen(FILE *out, unsigned depth) {
  if (!depth || rand() % 4 == 0) {
    fprintf(out, "%uu", (unsigned)rand());
    return;
  }
  int wrap = rand() % 2;
  if (wrap) fputc('(', out);
  gen(out, depth - 1);
  char op = "+-*/"[rand() % 4];
  fprintf(out, " %c ", op);
  if (op == '/') fprintf(out, "%du", rand() % 100 + 1);
  else gen(out, depth - 1);
  if (wrap) fputc(')', out);
}

int main(int argc, char *argv[]) {
  unsigned seed = argc > 2 ? strtoul(argv[2], NULL, 0) : time(NULL);
  srand(seed);
  int loop = 1;
  if (argc > 1) {
    sscanf(argv[1], "%d", &loop);
  }
  char dir[] = "/tmp/gen-expr-XXXXXX";
  if (!mkdtemp(dir) || chdir(dir)) return 1;
  FILE *src = fopen("oracle.c", "w");
  if (!src) return 1;
  fputs("#include <stdio.h>\nint main(void) {\n", src);
  for (int i = 0; i < loop; i++) {
    char *text = NULL;
    size_t len = 0;
    FILE *stream = open_memstream(&text, &len);
    assert(stream);
    gen(stream, 3);
    fclose(stream);
    fprintf(src, "printf(\"%%u %%s\\n\", %s, ", text);
    fputc('"', src);
    for (size_t j = 0; j < len; j++) if (text[j] != 'u') fputc(text[j], src);
    fputs("\");\n", src);
    free(text);
  }
  fputs("return 0; }\n", src);
  fclose(src);
  int status = system("cc -Wall -Werror oracle.c -o oracle && ./oracle");
  unlink("oracle.c");
  unlink("oracle");
  rmdir(dir);
  return status != 0;
}
