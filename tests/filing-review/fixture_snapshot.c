/* Real adapter integration fixture: link with src/autofile_api.c and src/af_json.c. */
#include "snapshot.h"
#include <string.h>
#include <stdio.h>
static unsigned gets, writes;
static const char *catalog = "{\"items\":["
    "{\"gizmo\":{\"id\":\"g-p-a\",\"display\":{\"name\":\"Duplicate\"},\"current_user_permission\":{\"can_write\":true}}},"
    "{\"gizmo\":{\"id\":\"g-p-b\",\"display\":{\"name\":\"Duplicate\"},\"current_user_permission\":{\"can_write\":true}}},"
    "{\"gizmo\":{\"id\":\"g-p-ro\",\"display\":{\"name\":\"Read only\"},\"current_user_permission\":{\"can_write\":false}}}],\"cursor\":null}";
static af_transport_result fixture(void *ctx,const af_request *r,af_response *out) {
    (void)ctx;
    static char response[512];
    if (r->method!=AF_HTTP_GET) { ++writes; return AF_TRANSPORT_REFUSED; }
    ++gets;
    out->workspace_fingerprint="fixture-workspace";
    out->status=200;
    const char *prefix="/backend-api/conversation/";
    if (!strcmp(r->path,"/backend-api/gizmos/snorlax/sidebar?owned_only=false&conversations_per_gizmo=0&limit=20")) {
        out->body=(const unsigned char*)catalog;
    } else if (!strncmp(r->path,prefix,strlen(prefix))) {
        const char *id=r->path+strlen(prefix);
        if (!strcmp(id,"missing")) { out->status=404; strcpy(response,"{}"); }
        else snprintf(response,sizeof(response),"{\"id\":\"%s\",\"gizmo_id\":%s}",id,
                      !strcmp(id,"already")?"\"g-p-a\"":"null");
        out->body=(const unsigned char*)response;
    } else return AF_TRANSPORT_REFUSED;
    out->body_length=strlen((const char*)out->body);
    return AF_TRANSPORT_DELIVERED;
}
int main(void) {
    af_client c={fixture,NULL,"fixture-workspace",1000000};
    const char *ids[]={"clear","mixed","weak","unscoreable","already","missing","readonly","unmapped","branch"};
    af_status status=af_filing_snapshot(&c,"synthetic",ids,sizeof(ids)/sizeof(ids[0]),stdout);
    if (status!=AF_OK || writes || gets!=10) {
        fprintf(stderr,"snapshot fixture failed: %s, GET=%u PATCH=%u\n",af_status_name(status),gets,writes);
        return 1;
    }
    fprintf(stderr,"snapshot fixture GET=%u PATCH=%u\n",gets,writes);
    return 0;
}
