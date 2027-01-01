<template>
  <b-card
    :header="t('title')"
    header-tag="h6"
    header-bg-variant="secondary"
    header-text-variant="white"
    class="mb-3"
  >
    <b-form @submit.stop.prevent>
      <b-form-group :label="t('installedVersion')" label-cols-sm="4">
        <b-form-input type="text" :model-value="currentVersion" disabled></b-form-input>
      </b-form-group>
      <b-alert variant="warning" :model-value="updateAvailable">
        <i18n-t keypath="updateAvailable">
          <template #latestVersion>
            <span>{{ latestVersion }}</span>
          </template>
          <template #github>
            <a :href="releasesUrl" class="alert-link" target="_blank" rel="noopener">GitHub</a>
          </template>
        </i18n-t>
      </b-alert>
      <b-form-group :label="t('updateFile')" label-cols-sm="4">
        <input
          ref="fileInput"
          class="form-control"
          type="file"
          accept=".bin"
          @change="file = $event.target.files[0] || null"
        />
      </b-form-group>
      <b-form-group label-cols-sm="4">
        <b-form-checkbox v-model="autoRestart" switch>{{ t('autoRestart') }}</b-form-checkbox>
      </b-form-group>
      <div v-if="progress > 0" class="progress mb-3" style="height: 1rem">
        <div
          class="progress-bar progress-bar-striped progress-bar-animated"
          role="progressbar"
          :style="{ width: progress + '%' }"
          :aria-valuenow="progress"
          aria-valuemin="0"
          aria-valuemax="100"
        ></div>
      </div>
      <b-alert variant="success" :model-value="showSuccess">{{ t("uploadSuccess") }}</b-alert>
      <restart v-if="showSuccess" ref="restart" class="mb-3"></restart>
      <b-alert variant="danger" v-model="showError" dismissible>{{ t("uploadError") }}</b-alert>
      <b-form-group label-cols-sm="9">
        <b-button
          variant="primary"
          class="w-100"
          :disabled="file == null || progress > 0 || showSuccess"
          @click="firmwareUpdateClick"
        >{{ t('upload') }}</b-button>
      </b-form-group>
    </b-form>
  </b-card>
</template>

<script>
import { useI18n } from "vue-i18n";
import Restart from "./restart.vue";

const AUTO_RESTART_KEY = "hb-rf-eth-auto-restart";

// numeric comparison of dotted versions, e.g. 1.10.0 > 1.9.2
function compareVersions(a, b) {
  const pa = String(a).split(/[.-]/).map(x => parseInt(x, 10) || 0);
  const pb = String(b).split(/[.-]/).map(x => parseInt(x, 10) || 0);
  for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
    const d = (pa[i] || 0) - (pb[i] || 0);
    if (d != 0) return d;
  }
  return 0;
}

export default {
  name: "FirmwareUpdate",
  components: {
    Restart
  },
  setup() {
    const { t } = useI18n({
      messages: {
        de: {
          title: "Firmware",
          installedVersion: "Installierte Version",
          updateAvailable:
            "Ein Update auf Version {latestVersion} ist auf {github} verfügbar.",
          updateFile: "Firmware Datei",
          upload: "Hochladen",
          autoRestart: "Nach dem Hochladen automatisch neu starten",
          uploadSuccess:
            "Die Firmware wurde erfolgreich hochgeladen. Sie wird mit dem nächsten Neustart aktiv.",
          uploadError: "Es ist ein Fehler aufgetreten."
        },
        en: {
          title: "Firmware",
          installedVersion: "Installed version",
          updateAvailable:
            "An update to version {latestVersion} is available at {github}.",
          updateFile: "Firmware file",
          upload: "Upload",
          autoRestart: "Restart automatically after the upload",
          uploadSuccess:
            "Firmware update successfully uploaded. It becomes active with the next restart.",
          uploadError: "An error occured."
        }
      }
    });
    return { t };
  },
  data() {
    return {
      file: null,
      autoRestart: localStorage.getItem(AUTO_RESTART_KEY) !== "false",
      showError: false,
      showSuccess: false,
      releasesUrl: "https://github.com/ahumpert/HB-RF-ETH/releases"
    };
  },
  computed: {
    currentVersion() {
      return this.$store.state.sysInfo.currentVersion;
    },
    latestVersion() {
      return this.$store.state.sysInfo.latestVersion;
    },
    updateAvailable() {
      const latest = this.latestVersion;
      return !!latest && latest != "n/a" && compareVersions(this.currentVersion, latest) < 0;
    },
    progress() {
      return this.$store.state.firmwareUpdate.progress;
    }
  },
  watch: {
    autoRestart(value) {
      localStorage.setItem(AUTO_RESTART_KEY, value ? "true" : "false");
    }
  },
  methods: {
    firmwareUpdateClick() {
      this.showError = false;
      this.showSuccess = false;
      this.$store.dispatch("firmwareUpdate/update", this.file).then(
        () => {
          this.showSuccess = true;
          this.file = null;
          if (this.$refs.fileInput) this.$refs.fileInput.value = "";
          if (this.autoRestart) {
            this.$nextTick(() => this.$refs.restart.start());
          }
        },
        () => {
          this.$store.commit("firmwareUpdate/progress", 0);
          this.showError = true;
        }
      );
    }
  },
  mounted() {
    this.$store.dispatch("sysInfo/update").catch(() => {});
  }
};
</script>
