/* TEST DOUBLE ONLY. Host smoke for wrapper when exact repository checkout is unavailable.
 * This is not an implementation of the provider JSON parser or authorization checks. */
#include "autofile_api.h"
#include <stdio.h>
#include <string.h>
static af_status get(const af_client *c,const char *path,af_response *r) {
    af_request req={0}; req.method=AF_HTTP_GET;
    snprintf(req.path,sizeof(req.path),"%s",path);
    if(c->send(c->context,&req,r)!=AF_TRANSPORT_DELIVERED) return AF_PROVIDER_REJECTED;
    if(strcmp(c->expected_workspace_fingerprint,r->workspace_fingerprint)) return AF_WRONG_WORKSPACE;
    return AF_OK;
}
af_status af_list_projects(const af_client *c,af_project *p,size_t cap,size_t *n) {
    if(cap<3) return AF_CAPACITY_EXCEEDED;
    af_response r;
    af_status s=get(c,"/backend-api/gizmos/snorlax/sidebar?owned_only=false&conversations_per_gizmo=0&limit=20",&r);
    if(s!=AF_OK) return s;
    if(r.status!=200) return AF_PROVIDER_REJECTED;
    /* Verify fixture response markers; deliberately not a generic parser. */
    if(!strstr((const char*)r.body,"g-p-a")||!strstr((const char*)r.body,"g-p-b")||!strstr((const char*)r.body,"g-p-ro"))return AF_SCHEMA_CHANGED;
    af_project a[3]={{"g-p-a","Duplicate",1},{"g-p-b","Duplicate",1},{"g-p-ro","Read only",0}};
    memcpy(p,a,sizeof(a)); *n=3; return AF_OK;
}
af_status af_get_thread(const af_client *c,const char *id,af_thread *t,unsigned *http) {
    char path[4096]; snprintf(path,sizeof(path),"/backend-api/conversation/%s",id);
    af_response r; af_status s=get(c,path,&r); if(s!=AF_OK)return s;
    *http=r.status; if(r.status==404)return AF_THREAD_NOT_FOUND;
    if(r.status!=200)return AF_PROVIDER_REJECTED;
    memset(t,0,sizeof(*t)); snprintf(t->id,sizeof(t->id),"%s",id);
    if(strstr((const char*)r.body,"\"gizmo_id\":\"g-p-a\"")) strcpy(t->project_id,"g-p-a");
    return AF_OK;
}
const char *af_status_name(af_status s) {
    return s==AF_OK?"ok":s==AF_THREAD_NOT_FOUND?"thread_not_found":"fixture_failure";
}
