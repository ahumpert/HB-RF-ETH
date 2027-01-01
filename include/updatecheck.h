/* 
 *  updatecheck.h is part of the HB-RF-ETH firmware - https://github.com/alexreinert/HB-RF-ETH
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

#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sysinfo.h"
#include "led.h"
#include "settings.h"

// Latest release is looked up via the redirect of
// https://github.com/<UPDATE_CHECK_REPO>/releases/latest -> .../releases/tag/v<version>
#ifndef UPDATE_CHECK_REPO
#define UPDATE_CHECK_REPO "ahumpert/HB-RF-ETH"
#endif

class UpdateCheck
{
private:
    Settings *_settings;
    SysInfo* _sysInfo;
    LED *_statusLED;
    TaskHandle_t _tHandle = NULL;   
    void _updateLatestVersion();
    char _latestVersion[33] = "n/a";

public:
    UpdateCheck(Settings *settings, SysInfo* sysInfo, LED *statusLED);
    void start();
    void stop();

    const char* getLatestVersion();

    void _taskFunc();
    void _setLatestVersionFromLocation(const char *location);
};