#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bare_world bare_world_t;
typedef uint32_t bare_entity_id;

typedef void (*bare_script_init_fn)(void* script_instance, bare_entity_id entity);
typedef void (*bare_script_update_fn)(void* script_instance, float dt);

bare_world_t* bare_world_create(void);
void bare_entity_add_script(bare_world_t* world, bare_entity_id id, const char* script_type_name);
void bare_script_call_update_all(bare_world_t* world, float dt);

#ifdef __cplusplus
}
#endif