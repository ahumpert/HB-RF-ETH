/* 
 *  updatecheck.cpp is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#include "updatecheck.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

static const char *TAG = "UpdateCheck";

void _update_check_task_func(void *parameter)
{
  ((UpdateCheck *)parameter)->_taskFunc();
}

// Compares dotted numeric versions ("1.10.0" > "1.9.2"), ignoring a leading "v"
// and any suffix after the numeric part. Returns <0, 0 or >0.
static int compareVersions(const char *a, const char *b)
{
  if (*a == 'v' || *a == 'V')
    a++;
  if (*b == 'v' || *b == 'V')
    b++;

  while (isdigit((unsigned char)*a) || isdigit((unsigned char)*b))
  {
    char *endA, *endB;
    long va = strtol(a, &endA, 10);
    long vb = strtol(b, &endB, 10);
    if (va != vb)
      return va < vb ? -1 : 1;
    a = (*endA == '.') ? endA + 1 : endA;
    b = (*endB == '.') ? endB + 1 : endB;
  }
  return 0;
}

static esp_err_t _http_event_handler(esp_http_client_event_t *evt)
{
  if (evt->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(evt->header_key, "Location") == 0)
  {
    ((UpdateCheck *)evt->user_data)->_setLatestVersionFromLocation(evt->header_value);
  }
  return ESP_OK;
}

UpdateCheck::UpdateCheck(Settings *settings, SysInfo *sysInfo, LED *statusLED) : _settings(settings), _sysInfo(sysInfo), _statusLED(statusLED)
{
}

void UpdateCheck::start()
{
  xTaskCreate(_update_check_task_func, "UpdateCheck", 6144, this, 3, &_tHandle);
}

void UpdateCheck::stop()
{
  vTaskDelete(_tHandle);
}

const char *UpdateCheck::getLatestVersion()
{
  return _latestVersion;
}

void UpdateCheck::_setLatestVersionFromLocation(const char *location)
{
  // Expected: https://github.com/<owner>/<repo>/releases/tag/v1.2.3
  const char *tag = strstr(location, "/releases/tag/");
  if (tag == NULL)
    return;
  tag += strlen("/releases/tag/");
  if (*tag == 'v' || *tag == 'V')
    tag++;

  size_t len = 0;
  while (tag[len] != 0 && (isalnum((unsigned char)tag[len]) || tag[len] == '.' || tag[len] == '-') && len < sizeof(_latestVersion) - 1)
    len++;

  if (len > 0 && isdigit((unsigned char)tag[0]))
  {
    memcpy(_latestVersion, tag, len);
    _latestVersion[len] = 0;
  }
}

void UpdateCheck::_updateLatestVersion()
{
  esp_http_client_config_t config = {};
  config.url = "https://github.com/" UPDATE_CHECK_REPO "/releases/latest";
  config.method = HTTP_METHOD_HEAD;
  config.disable_auto_redirect = true;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.event_handler = _http_event_handler;
  config.user_data = this;
  config.timeout_ms = 10000;
  config.buffer_size_tx = 1024;

  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == NULL)
    return;

  esp_err_t err = esp_http_client_perform(client);
  if (err != ESP_OK)
  {
    ESP_LOGW(TAG, "Update check failed: %s", esp_err_to_name(err));
  }
  else
  {
    ESP_LOGI(TAG, "Update check returned HTTP %d, latest version: %s", esp_http_client_get_status_code(client), _latestVersion);
  }

  esp_http_client_cleanup(client);
}

void UpdateCheck::_taskFunc()
{
  // some time for initial network connection
  vTaskDelay(30000 / portTICK_PERIOD_MS);

  for (;;)
  {
    if (_settings->getCheckForUpdates())
    {
      ESP_LOGI(TAG, "Start checking for the latest available firmware.");
      _updateLatestVersion();

      if (strcmp(_latestVersion, "n/a") != 0 && compareVersions(_sysInfo->getCurrentVersion(), _latestVersion) < 0)
      {
        ESP_LOGW(TAG, "An updated firmware with version %s is available.", _latestVersion);
        _statusLED->setState(LED_STATE_BLINK_SLOW);
      }
      else
      {
        ESP_LOGI(TAG, "There is no newer firmware available.");
      }
    }

    vTaskDelay((8 * 60 * 60000) / portTICK_PERIOD_MS); // 8h
  }

  vTaskDelete(NULL);
}
