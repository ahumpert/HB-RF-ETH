/* 
 *  webui.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
 *  
 *  Copyright 2022 Alexander Reinert
 *  
 *  The HB-RF-ETH firmware is licensed under a
 *  Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License.
 *  
 *  You should have received a copy of the license along with this
 *  work.  If not, see <http://creativecommons.org/licenses/by-nc-sa/4.0/>.
 *  
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *  
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <sys/param.h>
#include "webui.h"
#include "esp_log.h"
#include "cJSON.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "mbedtls/md.h"
#include "mbedtls/base64.h"

static const char *TAG = "WebUI";

#define EMBED_HANDLER(_uri, _resource, _contentType)                   \
    extern const char _resource[] asm("_binary_" #_resource "_start"); \
    extern const size_t _resource##_length asm(#_resource "_length");  \
    esp_err_t _resource##_handler_func(httpd_req_t *req)               \
    {                                                                  \
        return send_embedded_file(req, _contentType, _resource,        \
                                  _resource##_length);                 \
    };                                                                 \
    httpd_uri_t _resource##_handler = {                                \
        .uri = _uri,                                                   \
        .method = HTTP_GET,                                            \
        .handler = _resource##_handler_func,                           \
        .user_ctx = NULL};

// The WebUI files have fixed names and change with every firmware update, so
// browsers must revalidate them. The ETag is derived from the firmware image.
static const char *get_firmware_etag()
{
    static char etag[19] = {0};

    if (!etag[0])
    {
        const uint8_t *sha = esp_app_get_description()->app_elf_sha256;
        etag[0] = '"';
        for (int i = 0; i < 8; i++)
            snprintf(etag + 1 + i * 2, 3, "%02x", sha[i]);
        etag[17] = '"';
        etag[18] = 0;
    }

    return etag;
}

static esp_err_t send_embedded_file(httpd_req_t *req, const char *contentType, const char *data, size_t length)
{
    const char *etag = get_firmware_etag();
    char ifNoneMatch[64];

    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "ETag", etag);

    if (httpd_req_get_hdr_value_str(req, "If-None-Match", ifNoneMatch, sizeof(ifNoneMatch)) == ESP_OK && strcmp(ifNoneMatch, etag) == 0)
    {
        httpd_resp_set_status(req, "304 Not Modified");
        return httpd_resp_send(req, NULL, 0);
    }

    httpd_resp_set_type(req, contentType);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, data, length);
}

EMBED_HANDLER("/*", index_html_gz, "text/html")
EMBED_HANDLER("/main.js", main_js_gz, "application/javascript")
EMBED_HANDLER("/main.css", main_css_gz, "text/css")
EMBED_HANDLER("/favicon.ico", favicon_ico_gz, "image/x-icon")

static Settings *_settings;
static LED *_statusLED;
static SysInfo *_sysInfo;
static UpdateCheck *_updateCheck;
static Ethernet *_ethernet;
static RawUartUdpListener *_rawUartUdpListener;
static RadioModuleConnector *_radioModuleConnector;
static RadioModuleDetector *_radioModuleDetector;
static char _token[46];

const char *ip2str(ip4_addr_t addr, ip4_addr_t fallback)
{
    if (addr.addr == IPADDR_ANY || addr.addr == IPADDR_NONE)
    {
        if (fallback.addr == IPADDR_ANY || fallback.addr == IPADDR_NONE)
        {
            return "";
        }
        return ip4addr_ntoa(&fallback);
    }
    return ip4addr_ntoa(&addr);
}

const char *ip2str(ip4_addr_t addr)
{
    if (addr.addr == IPADDR_ANY || addr.addr == IPADDR_NONE)
    {
        return "";
    }
    return ip4addr_ntoa(&addr);
}

void formatRadioMAC(uint32_t radioMAC, char *buf)
{
    if (radioMAC == 0)
    {
        sprintf(buf, "n/a");
    }
    else
    {
        sprintf(buf, "0x%06" PRIX32, radioMAC);
    }
}

static bool constant_time_equals(const char *a, const char *b)
{
    size_t lenA = strlen(a), lenB = strlen(b);
    unsigned char diff = (lenA != lenB);
    for (size_t i = 0; i < lenA; i++)
        diff |= (unsigned char)a[i] ^ (unsigned char)b[i < lenB ? i : 0];
    return diff == 0;
}

esp_err_t validate_auth(httpd_req_t *req)
{
    char auth[60] = {0};
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) != ESP_OK)
        return ESP_FAIL;

    if (strncmp(auth, "Token ", 6) != 0)
        return ESP_FAIL;

    if (!constant_time_equals(auth + 6, _token))
        return ESP_FAIL;

    return ESP_OK;
}

static int _failedLogins = 0;
static int64_t _loginBlockedUntil = 0;

esp_err_t post_login_json_handler_func(httpd_req_t *req)
{
    if (esp_timer_get_time() < _loginBlockedUntil)
    {
        httpd_resp_set_status(req, "429 Too Many Requests");
        httpd_resp_sendstr(req, "429 Too Many Requests");
        return ESP_OK;
    }

    char buffer[1024];
    int len = httpd_req_recv(req, buffer, sizeof(buffer) - 1);

    if (len > 0)
    {
        buffer[len] = 0;

        cJSON *root = cJSON_Parse(buffer);

        char *password = cJSON_GetStringValue(cJSON_GetObjectItem(root, "password"));

        bool isAuthenticated = (password != NULL) && _settings->checkAdminPassword(password);

        if (isAuthenticated)
        {
            _failedLogins = 0;
        }
        else if (++_failedLogins >= 5)
        {
            // exponential backoff after 5 failed attempts: 1s, 2s, 4s, ... max. 5 minutes
            int shift = MIN(_failedLogins - 5, 9);
            int64_t delaySeconds = MIN((int64_t)1 << shift, (int64_t)300);
            _loginBlockedUntil = esp_timer_get_time() + delaySeconds * 1000000LL;
            ESP_LOGW(TAG, "%d failed logins, blocking login for %lld s", _failedLogins, (long long)delaySeconds);
        }

        cJSON_Delete(root);

        httpd_resp_set_type(req, "application/json");
        root = cJSON_CreateObject();

        cJSON_AddBoolToObject(root, "isAuthenticated", isAuthenticated);
        if (isAuthenticated)
        {
            cJSON_AddStringToObject(root, "token", _token);
        }

        const char *json = cJSON_Print(root);
        httpd_resp_sendstr(req, json);
        free((void *)json);
        cJSON_Delete(root);

        return ESP_OK;
    }

    return ESP_FAIL;
}

httpd_uri_t post_login_json_handler = {
    .uri = "/login.json",
    .method = HTTP_POST,
    .handler = post_login_json_handler_func,
    .user_ctx = NULL};

esp_err_t get_sysinfo_json_handler_func(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();

    cJSON *sysinfo = cJSON_AddObjectToObject(root, "sysInfo");

    // Serial numbers, radio addresses and the CCU address only for logged in users
    bool authenticated = validate_auth(req) == ESP_OK;
    cJSON_AddBoolToObject(sysinfo, "authenticated", authenticated);

    cJSON_AddStringToObject(sysinfo, "currentVersion", _sysInfo->getCurrentVersion());
    cJSON_AddStringToObject(sysinfo, "latestVersion", _updateCheck->getLatestVersion());

    cJSON_AddNumberToObject(sysinfo, "memoryUsage", _sysInfo->getMemoryUsage());
    cJSON_AddNumberToObject(sysinfo, "cpuUsage", _sysInfo->getCpuUsage());

    switch (_radioModuleDetector->getRadioModuleType())
    {
    case RADIO_MODULE_HM_MOD_RPI_PCB:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "HM-MOD-RPI-PCB");
        break;
    case RADIO_MODULE_RPI_RF_MOD:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "RPI-RF-MOD");
        break;
    default:
        cJSON_AddStringToObject(sysinfo, "radioModuleType", "-");
        break;
    }

    if (authenticated)
    {
        cJSON_AddStringToObject(sysinfo, "serial", _sysInfo->getSerialNumber());
        cJSON_AddStringToObject(sysinfo, "rawUartRemoteAddress", ip2str(_rawUartUdpListener->getConnectedRemoteAddress()));
        cJSON_AddStringToObject(sysinfo, "radioModuleSerial", _radioModuleDetector->getSerial());
        char radioMAC[9];
        formatRadioMAC(_radioModuleDetector->getBidCosRadioMAC(), radioMAC);
        cJSON_AddStringToObject(sysinfo, "radioModuleBidCosRadioMAC", radioMAC);
        formatRadioMAC(_radioModuleDetector->getHmIPRadioMAC(), radioMAC);
        cJSON_AddStringToObject(sysinfo, "radioModuleHmIPRadioMAC", radioMAC);
        cJSON_AddStringToObject(sysinfo, "radioModuleSGTIN", _radioModuleDetector->getSGTIN());
    }

    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);

    return ESP_OK;
}

httpd_uri_t get_sysinfo_json_handler = {
    .uri = "/sysinfo.json",
    .method = HTTP_GET,
    .handler = get_sysinfo_json_handler_func,
    .user_ctx = NULL};

void add_settings(cJSON *root)
{
    cJSON *settings = cJSON_AddObjectToObject(root, "settings");

    cJSON_AddStringToObject(settings, "hostname", _settings->getHostname());

    cJSON_AddBoolToObject(settings, "useDHCP", _settings->getUseDHCP());

    ip4_addr_t currentIP, currentNetmask, currentGateway, currentDNS1, currentDNS2;
    _ethernet->getNetworkSettings(&currentIP, &currentNetmask, &currentGateway, &currentDNS1, &currentDNS2);
    cJSON_AddStringToObject(settings, "localIP", ip2str(_settings->getLocalIP(), currentIP));
    cJSON_AddStringToObject(settings, "netmask", ip2str(_settings->getNetmask(), currentNetmask));
    cJSON_AddStringToObject(settings, "gateway", ip2str(_settings->getGateway(), currentGateway));
    cJSON_AddStringToObject(settings, "dns1", ip2str(_settings->getDns1(), currentDNS1));
    cJSON_AddStringToObject(settings, "dns2", ip2str(_settings->getDns2(), currentDNS2));

    cJSON_AddNumberToObject(settings, "timesource", _settings->getTimesource());

    cJSON_AddNumberToObject(settings, "dcfOffset", _settings->getDcfOffset());

    cJSON_AddNumberToObject(settings, "gpsBaudrate", _settings->getGpsBaudrate());

    cJSON_AddStringToObject(settings, "ntpServer", _settings->getNtpServer());

    cJSON_AddNumberToObject(settings, "ledBrightness", _settings->getLEDBrightness());
    cJSON_AddBoolToObject(settings, "checkForUpdates", _settings->getCheckForUpdates());
}

esp_err_t get_settings_json_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();

    add_settings(root);

    const char *json = cJSON_Print(root);
    httpd_resp_sendstr(req, json);
    free((void *)json);
    cJSON_Delete(root);

    return ESP_OK;
}

httpd_uri_t get_settings_json_handler = {
    .uri = "/settings.json",
    .method = HTTP_GET,
    .handler = get_settings_json_handler_func,
    .user_ctx = NULL};

ip4_addr_t cJSON_GetIPAddrValue(const cJSON *item)
{
    ip4_addr_t res{.addr = IPADDR_ANY};

    if (cJSON_IsString(item))
    {
        ip4addr_aton(item->valuestring, &res);
    }

    return res;
}

int cJSON_GetIntValue(const cJSON *item, int defaultValue)
{
    return cJSON_IsNumber(item) ? item->valueint : defaultValue;
}

bool cJSON_GetBoolValue(const cJSON *item)
{
    if (cJSON_IsBool(item))
    {
        return item->type == cJSON_True;
    }

    return false;
}

esp_err_t post_settings_json_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    char buffer[1024];
    int len = httpd_req_recv(req, buffer, sizeof(buffer) - 1);

    if (len > 0)
    {
        buffer[len] = 0;
        cJSON *root = cJSON_Parse(buffer);
        if (root == NULL)
        {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
            return ESP_OK;
        }

        char *adminPassword = cJSON_GetStringValue(cJSON_GetObjectItem(root, "adminPassword"));

        char *hostname = cJSON_GetStringValue(cJSON_GetObjectItem(root, "hostname"));
        bool useDHCP = cJSON_GetBoolValue(cJSON_GetObjectItem(root, "useDHCP"));
        ip4_addr_t localIP = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "localIP"));
        ip4_addr_t netmask = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "netmask"));
        ip4_addr_t gateway = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "gateway"));
        ip4_addr_t dns1 = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "dns1"));
        ip4_addr_t dns2 = cJSON_GetIPAddrValue(cJSON_GetObjectItem(root, "dns2"));

        if (hostname == NULL)
            hostname = _settings->getHostname();

        timesource_t timesource = (timesource_t)cJSON_GetIntValue(cJSON_GetObjectItem(root, "timesource"), _settings->getTimesource());
        if (timesource < TIMESOURCE_NTP || timesource > TIMESOURCE_GPS)
            timesource = _settings->getTimesource();

        int dcfOffset = cJSON_GetIntValue(cJSON_GetObjectItem(root, "dcfOffset"), _settings->getDcfOffset());

        int gpsBaudrate = cJSON_GetIntValue(cJSON_GetObjectItem(root, "gpsBaudrate"), _settings->getGpsBaudrate());
        if (gpsBaudrate < 1200 || gpsBaudrate > 921600)
            gpsBaudrate = _settings->getGpsBaudrate();

        char *ntpServer = cJSON_GetStringValue(cJSON_GetObjectItem(root, "ntpServer"));
        if (ntpServer == NULL)
            ntpServer = _settings->getNtpServer();

        int ledBrightness = cJSON_GetIntValue(cJSON_GetObjectItem(root, "ledBrightness"), _settings->getLEDBrightness());
        ledBrightness = MAX(0, MIN(ledBrightness, 100));

        if (adminPassword && strlen(adminPassword) > 0)
            _settings->setAdminPassword(adminPassword);

        _settings->setNetworkSettings(hostname, useDHCP, localIP, netmask, gateway, dns1, dns2);
        _settings->setTimesource(timesource);
        _settings->setDcfOffset(dcfOffset);
        _settings->setGpsBaudrate(gpsBaudrate);
        _settings->setNtpServer(ntpServer);
        _settings->setLEDBrightness(ledBrightness);

        cJSON *checkForUpdates = cJSON_GetObjectItem(root, "checkForUpdates");
        if (cJSON_IsBool(checkForUpdates))
            _settings->setCheckForUpdates(cJSON_IsTrue(checkForUpdates));

        _settings->save();

        cJSON_Delete(root);

        httpd_resp_set_type(req, "application/json");
        root = cJSON_CreateObject();

        add_settings(root);

        const char *json = cJSON_Print(root);
        httpd_resp_sendstr(req, json);
        free((void *)json);
        cJSON_Delete(root);

        return ESP_OK;
    }

    return ESP_FAIL;
}

httpd_uri_t post_settings_json_handler = {
    .uri = "/settings.json",
    .method = HTTP_POST,
    .handler = post_settings_json_handler_func,
    .user_ctx = NULL};

#define OTA_CHECK(a, status, str, ...)                                            \
    do                                                                            \
    {                                                                             \
        if (!(a))                                                                 \
        {                                                                         \
            ESP_LOGE(TAG, "%s(%d): " str, __FUNCTION__, __LINE__, ##__VA_ARGS__); \
            httpd_resp_send_err(req, status, str);                                \
            goto err;                                                             \
        }                                                                         \
    } while (0)

static const char *find_bytes(const char *haystack, size_t haystack_len, const char *needle)
{
    size_t needle_len = strlen(needle);
    if (needle_len == 0 || haystack_len < needle_len)
        return NULL;
    for (size_t i = 0; i <= haystack_len - needle_len; i++)
    {
        if (memcmp(haystack + i, needle, needle_len) == 0)
            return haystack + i;
    }
    return NULL;
}

// Receives exactly up to len bytes, retrying on socket timeouts. Returns bytes read or <0 on error.
static int recv_retry(httpd_req_t *req, char *buf, size_t len)
{
    int retries = 0;
    for (;;)
    {
        int r = httpd_req_recv(req, buf, len);
        if (r == HTTPD_SOCK_ERR_TIMEOUT && ++retries <= 5)
            continue;
        return r;
    }
}

esp_err_t post_ota_update_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    esp_ota_handle_t ota_handle = 0;
    bool ota_started = false;

    char ota_buff[1024 + 1];
    const int content_length = req->content_len;
    int content_received = 0;
    int image_written = 0;
    int image_length = 0;
    int recv_len;

    // multipart/form-data: everything after the part headers is written; data following the
    // image (closing boundary, further form fields) is ignored by the image verification
    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
    OTA_CHECK(update_partition != NULL, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition available");
    OTA_CHECK(content_length > 0, HTTPD_400_BAD_REQUEST, "Empty upload");

    // first chunk: skip the multipart part headers
    recv_len = recv_retry(req, ota_buff, MIN(content_length, (int)sizeof(ota_buff) - 1));
    OTA_CHECK(recv_len > 0, HTTPD_400_BAD_REQUEST, "Could not receive upload");
    content_received = recv_len;
    ota_buff[recv_len] = 0;

    {
        const char *header_end = find_bytes(ota_buff, recv_len, "\r\n\r\n");
        OTA_CHECK(header_end != NULL, HTTPD_400_BAD_REQUEST, "Invalid multipart upload");

        int header_len = (header_end + 4) - ota_buff;
        image_length = content_length - header_len;
        OTA_CHECK(image_length > 0 && (size_t)image_length <= update_partition->size + 1024, HTTPD_400_BAD_REQUEST, "Invalid firmware size");

        OTA_CHECK(esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle) == ESP_OK, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not start OTA");
        ota_started = true;
        ESP_LOGW(TAG, "Begin OTA Update to partition %s, upload size: %d", update_partition->label, image_length);
        _statusLED->setState(LED_STATE_BLINK_FAST);

        int chunk = MIN(recv_len - header_len, image_length);
        OTA_CHECK(esp_ota_write(ota_handle, header_end + 4, chunk) == ESP_OK, HTTPD_500_INTERNAL_SERVER_ERROR, "Error writing OTA");
        image_written += chunk;
    }

    while (content_received < content_length)
    {
        recv_len = recv_retry(req, ota_buff, MIN(content_length - content_received, (int)sizeof(ota_buff) - 1));
        OTA_CHECK(recv_len > 0, HTTPD_400_BAD_REQUEST, "Upload interrupted");
        content_received += recv_len;

        int chunk = MIN(recv_len, image_length - image_written);
        if (chunk > 0)
        {
            OTA_CHECK(esp_ota_write(ota_handle, ota_buff, chunk) == ESP_OK, HTTPD_500_INTERNAL_SERVER_ERROR, "Error writing OTA");
            image_written += chunk;
        }
    }

    {
        // esp_ota_end() releases the handle regardless of its result
        ota_started = false;
        esp_err_t end_result = esp_ota_end(ota_handle);
        OTA_CHECK(end_result == ESP_OK, HTTPD_400_BAD_REQUEST, "Invalid firmware image");
    }
    OTA_CHECK(esp_ota_set_boot_partition(update_partition) == ESP_OK, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not activate new firmware");

    ESP_LOGI(TAG, "OTA finished, please restart to activate new firmware.");
    httpd_resp_sendstr(req, "Firmware update completed, please restart to activate new firmware.");

    _statusLED->setState(LED_STATE_OFF);
    return ESP_OK;

err:
    if (ota_started)
        esp_ota_abort(ota_handle);
    _statusLED->setState(LED_STATE_OFF);
    return ESP_OK;
}

httpd_uri_t post_ota_update_handler = {
    .uri = "/ota_update",
    .method = HTTP_POST,
    .handler = post_ota_update_handler_func,
    .user_ctx = NULL};

static esp_timer_handle_t _restartTimer = NULL;

static void restart_timer_callback(void *arg)
{
    ESP_LOGW(TAG, "Restarting as requested via WebUI");
    esp_restart();
}

// Restart after a short delay, so the HTTP response is still delivered
static esp_err_t schedule_restart(uint32_t delayMs)
{
    if (_restartTimer == NULL)
    {
        esp_timer_create_args_t args = {};
        args.callback = restart_timer_callback;
        args.name = "webui_restart";
        if (esp_timer_create(&args, &_restartTimer) != ESP_OK)
        {
            _restartTimer = NULL;
            return ESP_FAIL;
        }
    }

    esp_timer_stop(_restartTimer); // not running is fine
    return esp_timer_start_once(_restartTimer, (uint64_t)delayMs * 1000);
}

esp_err_t post_restart_json_handler_func(httpd_req_t *req)
{
    if (validate_auth(req) != ESP_OK)
    {
        httpd_resp_set_status(req, "401 Not authorized");
        httpd_resp_sendstr(req, "401 Not authorized");
        return ESP_OK;
    }

    // discard a request body, if any
    char buffer[64];
    int remaining = req->content_len;
    while (remaining > 0)
    {
        int len = httpd_req_recv(req, buffer, MIN(remaining, (int)sizeof(buffer)));
        if (len <= 0)
            break;
        remaining -= len;
    }

    if (schedule_restart(1000) != ESP_OK)
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Could not schedule restart");
        return ESP_OK;
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"restarting\":true}");
    return ESP_OK;
}

httpd_uri_t post_restart_json_handler = {
    .uri = "/restart.json",
    .method = HTTP_POST,
    .handler = post_restart_json_handler_func,
    .user_ctx = NULL};

WebUI::WebUI(Settings *settings, LED *statusLED, SysInfo *sysInfo, UpdateCheck *updateCheck, Ethernet *ethernet, RawUartUdpListener *rawUartUdpListener, RadioModuleConnector *radioModuleConnector, RadioModuleDetector *radioModuleDetector)
{
    _settings = settings;
    _statusLED = statusLED;
    _sysInfo = sysInfo;
    _ethernet = ethernet;
    _updateCheck = updateCheck;
    _rawUartUdpListener = rawUartUdpListener;
    _radioModuleConnector = radioModuleConnector;
    _radioModuleDetector = radioModuleDetector;

    char tokenBase[21];
    *((uint32_t *)tokenBase) = esp_random();
    *((uint32_t *)(tokenBase + sizeof(uint32_t))) = esp_random();
    strcpy(tokenBase + 2 * sizeof(uint32_t), _sysInfo->getSerialNumber());

    unsigned char shaResult[32];

    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
    mbedtls_md_starts(&ctx);
    mbedtls_md_update(&ctx, (unsigned char *)tokenBase, 20);
    mbedtls_md_finish(&ctx, shaResult);
    mbedtls_md_free(&ctx);

    size_t tokenLength;
    mbedtls_base64_encode((unsigned char *)_token, sizeof(_token), &tokenLength, shaResult, sizeof(shaResult));
    _token[tokenLength] = 0;
}

void WebUI::start()
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.max_uri_handlers = 12;
    config.uri_match_fn = httpd_uri_match_wildcard;

    httpd_handle_t _httpd_handle = NULL;

    if (httpd_start(&_httpd_handle, &config) == ESP_OK)
    {
        httpd_register_uri_handler(_httpd_handle, &post_login_json_handler);
        httpd_register_uri_handler(_httpd_handle, &get_sysinfo_json_handler);
        httpd_register_uri_handler(_httpd_handle, &get_settings_json_handler);
        httpd_register_uri_handler(_httpd_handle, &post_settings_json_handler);
        httpd_register_uri_handler(_httpd_handle, &post_ota_update_handler);
        httpd_register_uri_handler(_httpd_handle, &post_restart_json_handler);

        httpd_register_uri_handler(_httpd_handle, &main_js_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &main_css_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &favicon_ico_gz_handler);
        httpd_register_uri_handler(_httpd_handle, &index_html_gz_handler);
    }
}

void WebUI::stop()
{
    httpd_stop(_httpd_handle);
}