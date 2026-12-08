#ifndef OPENFORGE_FABERLIVE_H
#define OPENFORGE_FABERLIVE_H

#ifdef __cplusplus
extern "C" {
#endif

void openforge_faberlive_record_event(char const *event_type, char const *detail, int objects_count);

#ifdef __cplusplus
}
#endif

#endif /* OPENFORGE_FABERLIVE_H */
