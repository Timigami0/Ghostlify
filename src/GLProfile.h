#ifndef GL_PROFILE_H
#define GL_PROFILE_H

#define GL_MARKETING_LEN 32
#define GL_MACHINE_LEN 24
#define GL_MODEL_LEN 16
#define GL_SPOOF_OS_MIN 15
#define GL_SPOOF_OS_MAX 18
#define GL_VERSION_COMPONENT_MAX 9999

typedef enum {
    GL_OK = 0,
    GL_ERR_NULL,
    GL_ERR_UNKNOWN_DEVICE,
    GL_ERR_MISMATCH,
    GL_ERR_OS_RANGE,
    GL_ERR_PARSE,
    GL_ERR_STRING
} GLStatus;

typedef struct GLProfile {
    char marketing[GL_MARKETING_LEN]; /* e.g. "iPhone 13 Pro" */
    char machine[GL_MACHINE_LEN];     /* hw.machine, e.g. "iPhone14,2" */
    char model[GL_MODEL_LEN];         /* hw.model board id, e.g. "D63AP" */
    int os_major, os_minor, os_patch;
} GLProfile;

typedef struct GLDevice {
    const char *marketing;
    const char *machine;
    const char *model;
    int min_ios_major; /* iOS it shipped with */
    int max_ios_major; /* last supported iOS */
} GLDevice;

extern const GLDevice gl_devices[];
extern const int gl_device_count;

const char *gl_status_name(GLStatus s);
const GLDevice *gl_device_for_machine(const char *machine);
int gl_darwin_major_for_ios(int ios_major);
GLStatus gl_parse_version(const char *s, int *maj, int *min, int *patch);
GLStatus gl_profile_make(const char *machine, const char *os_version, GLProfile *out);
GLStatus gl_profile_validate(const GLProfile *p);

#endif
