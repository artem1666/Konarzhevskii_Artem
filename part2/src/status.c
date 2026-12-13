#include "lab.h"

const char *lab_status_name(int status)
{
    switch (status) {
    case LAB_OK:        return "LAB_OK";
    case LAB_EEMPTY:    return "LAB_EEMPTY";
    case LAB_EOVERFLOW: return "LAB_EOVERFLOW";
    case LAB_EBADARG:   return "LAB_EBADARG";
    default:            return "LAB_E?";
    }
}
