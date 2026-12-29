#include "snapshot.h"
#include <stdlib.h>
#include <string.h>

/* Independent transport guard: no PATCH reaches the supplied transport. */
static af_transport_result get_only(void *context, const af_request *request,
                                    af_response *response) {
    const af_client *client = context;
    if (request->method != AF_HTTP_GET || request->body[0]) return AF_TRANSPORT_REFUSED;
    return client->send(client->context, request, response);
}
static void string(FILE *out, const char *s) {
    fputc('"', out);
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', out); fputc(c, out); }
        else if (c < 32) fprintf(out, "\\u%04x", (unsigned)c);
        else fputc(c, out);
    }
    fputc('"', out);
}
af_status af_filing_snapshot(const af_client *client, const char *kind,
                             const char *const *ids, size_t count, FILE *out) {
    if (!client || !client->send || !client->expected_workspace_fingerprint ||
        !client->expected_workspace_fingerprint[0] || !kind ||
        (strcmp(kind,"synthetic") && strcmp(kind,"private")) || !out ||
        (!ids && count) || count > 10000) return AF_INVALID_ARGUMENT;
    af_client readonly = *client;
    readonly.send = get_only;
    readonly.context = (void *)client;
    af_project projects[256]; size_t n = 0;
    af_status status = af_list_projects(&readonly, projects, 256, &n);
    if (status != AF_OK) return status;
    fprintf(out,"{\"schema\":1,\"kind\":"); string(out,kind);
    fprintf(out,",\"workspace\":"); string(out,client->expected_workspace_fingerprint);
    fprintf(out,",\"projects\":[");
    for (size_t i=0; i<n; ++i) {
        if (i) fputc(',',out);
        fprintf(out,"{\"id\":"); string(out,projects[i].id);
        fprintf(out,",\"name\":"); string(out,projects[i].name);
        fprintf(out,",\"can_write\":%s}",projects[i].can_write?"true":"false");
    }
    fprintf(out,"],\"threads\":[");
    for (size_t i=0; i<count; ++i) {
        af_thread t; unsigned http = 0;
        if (!ids[i]) return AF_INVALID_ARGUMENT;
        status = af_get_thread(&readonly,ids[i],&t,&http);
        /* Refuse the whole snapshot on transport/schema/account failures. A missing
           or ineligible individual thread may be recorded, but never resolved. */
        if (status != AF_OK && status != AF_THREAD_NOT_FOUND && status != AF_THREAD_INELIGIBLE)
            return status;
        if (status == AF_OK && strcmp(t.id,ids[i])) return AF_SCHEMA_CHANGED;
        if (i) fputc(',',out);
        fprintf(out,"{\"id\":"); string(out,ids[i]);
        fprintf(out,",\"status\":"); string(out,af_status_name(status));
        fprintf(out,",\"project_id\":");
        if (status == AF_OK) string(out,t.project_id); else fprintf(out,"null");
        fputc('}',out);
    }
    fprintf(out,"],\"complete\":true}\n");
    return fflush(out)==0 && !ferror(out) ? AF_OK : AF_PROVIDER_REJECTED;
}
