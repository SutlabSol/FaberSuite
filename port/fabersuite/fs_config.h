#ifndef FS_CONFIG_H
#define FS_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

enum fs_layout_mode
{
	FS_LAYOUT_GRID = 0,
	FS_LAYOUT_VERTICAL = 1,
	FS_LAYOUT_HORIZONTAL = 2
};

struct fs_config
{
	int layout;              /* FS_LAYOUT_* */
	int show_openforge;      /* default 0 */
	int show_spv3;           /* default 0 */
	int show_stubbs;         /* default 0 */
	int show_opence;         /* default 0 */
	int show_content_evolved;/* default 0 */
	int show_chupathingy;    /* default 0 */
	int auto_check_updates;  /* default 1 */
	int show_presence;       /* default 1 */
	char maps_dir[512];
	char shared_forge_dir[512];
	char api_base_url[256];
};

void fs_config_set_defaults(struct fs_config *cfg);
int fs_config_load(struct fs_config *cfg, const char *toml_path);
int fs_config_save(const struct fs_config *cfg, const char *toml_path);
const char *fs_layout_to_string(int layout);
int fs_layout_from_string(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* FS_CONFIG_H */
