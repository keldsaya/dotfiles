#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <libgen.h>
#include <json-c/json.h>
#include <wordexp.h>

// Helper to create directories recursively (mkdir -p equivalent)
void mkdir_p(const char *path) {
  char tmp[256];
  char *p = NULL;
  size_t len;

  snprintf(tmp, sizeof(tmp), "%s", path);
  len = strlen(tmp);
  if (tmp[len - 1] == '/') tmp[len - 1] = 0;
  for (p = tmp + 1; *p; p++) {
    if (*p == '/') {
      *p = 0;
      mkdir(tmp, S_IRWXU);
      *p = '/';
    }
  }
}

// Expands environment variables like $HOME
char* expand_path(const char* path) {
  wordexp_t p;
  char* result = NULL;
  if (wordexp(path, &p, 0) == 0) {
    if (p.we_wordc > 0) {
      result = strdup(p.we_wordv[0]);
    }
    wordfree(&p);
  }
  return result;
}

int main() {
  char cwd[1024];
  if (getcwd(cwd, sizeof(cwd)) == NULL) {
    perror("getcwd() error");
    return 1;
  }
  
  char index_path[1024];
  snprintf(index_path, sizeof(index_path), "%s/configs/index.json", cwd);

  // Load JSON file
  struct json_object *obj = json_object_from_file(index_path);
  if (!obj) {
    fprintf(stderr, "Error: Failed to read or parse %s\n", index_path);
    return 1;
  }

  printf("--- Dotfiles Initialization ---\n");

  // Iterate over JSON object entries
  json_object_object_foreach(obj, key, val) {
    const char *target_raw = json_object_get_string(val);
    char *target_expanded = expand_path(target_raw);

    if (!target_expanded) {
      fprintf(stderr, "Error expanding path for: %s\n", key);
      continue;
    }

    // Define source file path
    char source_path[1024];
    snprintf(source_path, sizeof(source_path), "%s/configs/%s", cwd, key);

    // Check if source file exists
    if (access(source_path, F_OK) == -1) {
      printf("SKIPPED: Source file '%s' not found\n", source_path);
      free(target_expanded);
      continue;
    }

    // Create target parent directory
    char *target_dir = strdup(target_expanded);
    mkdir_p(dirname(target_dir));
    free(target_dir);

    // Remove existing file/link and create new symlink
    unlink(target_expanded);
    if (symlink(source_path, target_expanded) == 0) {
      printf("LINKED:  %s -> %s\n", key, target_expanded);
    } else {
      perror("ERROR:   Failed to create symlink");
    }

    free(target_expanded);
  }

  json_object_put(obj);
  printf("--- Finished ---\n");
  return 0;
}
