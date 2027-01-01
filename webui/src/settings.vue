<template>
  <b-card
    :header="t('title')"
    header-tag="h6"
    header-bg-variant="secondary"
    header-text-variant="white"
    class="mb-3"
  >
    <b-form @submit.stop.prevent>
      <b-form-group :label="t('changePassword')" label-cols-sm="4">
        <b-form-input
          type="password"
          v-model="v$.adminPassword.$model"
          :state="validateState('adminPassword')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('repeatPassword')" label-cols-sm="4">
        <b-form-input
          type="password"
          v-model="v$.adminPasswordRepeat.$model"
          :state="validateState('adminPasswordRepeat')"
        ></b-form-input>
      </b-form-group>
      <hr />
      <b-form-group :label="t('hostname')" label-cols-sm="4">
        <b-form-input
          type="text"
          v-model.trim="v$.hostname.$model"
          :state="validateState('hostname')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('dhcp')" label-cols-sm="4">
        <b-form-radio-group buttons v-model="useDHCP">
          <b-form-radio :value="true">{{ t('enabled') }}</b-form-radio>
          <b-form-radio :value="false">{{ t('disabled') }}</b-form-radio>
        </b-form-radio-group>
      </b-form-group>
      <b-form-group :label="t('ipAddress')" label-cols-sm="4" v-if="!useDHCP">
        <b-form-input
          type="text"
          v-model.trim="v$.localIP.$model"
          :state="validateState('localIP')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('netmask')" label-cols-sm="4" v-if="!useDHCP">
        <b-form-input
          type="text"
          v-model.trim="v$.netmask.$model"
          :state="validateState('netmask')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('gateway')" label-cols-sm="4" v-if="!useDHCP">
        <b-form-input
          type="text"
          v-model.trim="v$.gateway.$model"
          :state="validateState('gateway')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('dns1')" label-cols-sm="4" v-if="!useDHCP">
        <b-form-input type="text" v-model.trim="v$.dns1.$model" :state="validateState('dns1')"></b-form-input>
      </b-form-group>
      <b-form-group :label="t('dns2')" label-cols-sm="4" v-if="!useDHCP">
        <b-form-input type="text" v-model.trim="v$.dns2.$model" :state="validateState('dns2')"></b-form-input>
      </b-form-group>
      <hr />
      <b-form-group :label="t('timesource')" label-cols-sm="4">
        <b-form-radio-group buttons v-model="timesource">
          <b-form-radio :value="0">{{ t('ntp') }}</b-form-radio>
          <b-form-radio :value="1">{{ t('dcf') }}</b-form-radio>
          <b-form-radio :value="2">{{ t('gps') }}</b-form-radio>
        </b-form-radio-group>
      </b-form-group>
      <b-form-group :label="t('ntpServer')" label-cols-sm="4" v-if="isNtpActivated">
        <b-form-input
          type="text"
          v-model.trim="v$.ntpServer.$model"
          :state="validateState('ntpServer')"
        ></b-form-input>
      </b-form-group>
      <b-form-group :label="t('dcfOffset')" label-cols-sm="4" v-if="isDcfActivated">
        <b-input-group append="µs">
          <b-form-input
            type="number"
            v-model.number="v$.dcfOffset.$model"
            min="0"
            :state="validateState('dcfOffset')"
          ></b-form-input>
        </b-input-group>
      </b-form-group>
      <b-form-group :label="t('gpsBaudrate')" label-cols-sm="4" v-if="isGpsActivated">
        <b-form-select v-model="gpsBaudrate">
          <b-form-select-option :value="4800">4800</b-form-select-option>
          <b-form-select-option :value="9600">9600</b-form-select-option>
          <b-form-select-option :value="19200">19200</b-form-select-option>
          <b-form-select-option :value="38400">38400</b-form-select-option>
          <b-form-select-option :value="57600">57600</b-form-select-option>
          <b-form-select-option :value="115200">115200</b-form-select-option>
        </b-form-select>
      </b-form-group>
      <hr />
      <b-form-group :label="t('ledBrightness')" label-cols-sm="4">
        <b-input-group append="%">
          <b-form-select v-model="ledBrightness">
            <b-form-select-option :value="0">0</b-form-select-option>
            <b-form-select-option :value="5">5</b-form-select-option>
            <b-form-select-option :value="10">10</b-form-select-option>
            <b-form-select-option :value="25">25</b-form-select-option>
            <b-form-select-option :value="50">50</b-form-select-option>
            <b-form-select-option :value="75">75</b-form-select-option>
            <b-form-select-option :value="100">100</b-form-select-option>
          </b-form-select>
        </b-input-group>
      </b-form-group>
      <b-form-group :label="t('checkForUpdates')" label-cols-sm="4" :description="t('checkForUpdatesHint')">
        <b-form-radio-group buttons v-model="checkForUpdates">
          <b-form-radio :value="true">{{ t('enabled') }}</b-form-radio>
          <b-form-radio :value="false">{{ t('disabled') }}</b-form-radio>
        </b-form-radio-group>
      </b-form-group>

      <b-alert variant="success" v-model="showSuccess" dismissible>{{ t("saveSuccess") }}</b-alert>
      <restart v-if="showSuccess" class="mb-3"></restart>
      <b-alert variant="danger" v-model="showError" dismissible>{{ t("saveError") }}</b-alert>

      <b-form-group label-cols-sm="9">
        <b-button
          variant="primary"
          class="w-100"
          @click="saveSettingsClick"
          :disabled="v$.$errors.length > 0 || saving"
        >{{ t('save') }}</b-button>
      </b-form-group>
    </b-form>
  </b-card>
</template>

<script>
import { useI18n } from "vue-i18n";
import Restart from "./restart.vue";
import { useVuelidate } from "@vuelidate/core";
import {
  required,
  requiredIf,
  minLength,
  maxLength,
  numeric,
  ipAddress,
  sameAs,
  helpers
} from "@vuelidate/validators";

const hostname = helpers.regex(/^[a-zA-Z0-9_-]{1,63}$/);
const domainname = helpers.regex(/^([a-zA-Z0-9_-]{1,63}\.)*[a-zA-Z0-9_-]{1,63}$/);

const FIELDS = [
  "hostname", "useDHCP", "localIP", "netmask", "gateway", "dns1", "dns2",
  "timesource", "dcfOffset", "gpsBaudrate", "ntpServer", "ledBrightness", "checkForUpdates"
];

const MESSAGES = {
  de: {
    title: "Einstellungen",
    changePassword: "Passwort ändern",
    repeatPassword: "Passwort wiederholen",
    hostname: "Hostname",
    dhcp: "DHCP",
    enabled: "Aktiv",
    disabled: "Deaktiviert",
    ipAddress: "IP Adresse",
    netmask: "Netzmaske",
    gateway: "Gateway",
    dns1: "Primärer DNS Server",
    dns2: "Sekundärer DNS Server",
    timesource: "Zeitquelle",
    ntp: "NTP",
    dcf: "DCF",
    gps: "GPS",
    ntpServer: "NTP Server",
    dcfOffset: "DCF Versatz",
    gpsBaudrate: "GPS Baudrate",
    ledBrightness: "LED Helligkeit",
    checkForUpdates: "Nach Updates suchen",
    checkForUpdatesHint: "Prüft alle 8 Stunden die neueste Version auf GitHub (ohne Seriennummer).",
    save: "Speichern",
    saveSuccess:
      "Einstellungen wurden erfolgreich gespeichert. Bitte starten Sie das System neu um sie zu übernehmen.",
    saveError:
      "Beim Speichern der Einstellungen ist ein Fehler aufgetreten."
  },
  en: {
    title: "Settings",
    changePassword: "Change Password",
    repeatPassword: "Repeat Password",
    hostname: "Hostname",
    dhcp: "DHCP",
    enabled: "Enabled",
    disabled: "Disabled",
    ipAddress: "IP address",
    netmask: "Netmask",
    gateway: "Gateway",
    dns1: "Primary DNS",
    dns2: "Secondary DNS",
    timesource: "Timesource",
    ntp: "NTP",
    dcf: "DCF",
    gps: "GPS",
    ntpServer: "NTP Server",
    dcfOffset: "DCF Offset",
    gpsBaudrate: "GPS Baudrate",
    ledBrightness: "LED brightness",
    checkForUpdates: "Check for updates",
    checkForUpdatesHint: "Checks GitHub for the latest release every 8 hours (no serial number is sent).",
    save: "Save",
    saveSuccess:
      "Settings were successfully saved. Please restart to take them effect.",
    saveError: "An error occured while saving the settings."
  }
};

export default {
  name: "Settings",
  components: {
    Restart
  },
  setup() {
    const { t } = useI18n({
      messages: MESSAGES
    });
    return { t, v$: useVuelidate() };
  },
  data() {
    return {
      adminPassword: "",
      adminPasswordRepeat: "",
      hostname: "",
      useDHCP: true,
      localIP: "",
      netmask: "",
      gateway: "",
      dns1: "",
      dns2: "",
      timesource: 0,
      dcfOffset: 0,
      gpsBaudrate: 9600,
      ntpServer: "",
      ledBrightness: 100,
      checkForUpdates: false,

      saving: false,
      showSuccess: false,
      showError: false
    };
  },
  created() {
    this.applySettings(this.$store.state.settings);

    this.unwatch = this.$store.watch(
      state => state.settings,
      value => this.applySettings(value),
      { deep: true }
    );
  },
  beforeUnmount() {
    this.unwatch();
  },
  computed: {
    isNtpActivated() {
      return this.timesource == 0;
    },
    isDcfActivated() {
      return this.timesource == 1;
    },
    isGpsActivated() {
      return this.timesource == 2;
    }
  },
  validations() {
    const staticIP = requiredIf(() => !this.useDHCP);
    return {
      adminPassword: {
        minLength: minLength(5),
        maxLength: maxLength(32)
      },
      adminPasswordRepeat: {
        sameAsPassword: sameAs(this.adminPassword)
      },
      hostname: {
        required,
        hostname,
        maxLength: maxLength(32)
      },
      localIP: { required: staticIP, ipAddress },
      netmask: { required: staticIP, ipAddress },
      gateway: { required: staticIP, ipAddress },
      dns1: { required: staticIP, ipAddress },
      dns2: { ipAddress },
      ntpServer: {
        required: requiredIf(() => this.isNtpActivated),
        domainname,
        maxLength: maxLength(64)
      },
      dcfOffset: {
        required: requiredIf(() => this.isDcfActivated),
        numeric
      }
    };
  },
  mounted() {
    this.$store.dispatch("settings/load").catch(() => {});
  },
  methods: {
    applySettings(value) {
      for (const field of FIELDS) {
        this[field] = value[field];
      }
    },
    validateState(name) {
      const { $dirty, $error } = this.v$[name];
      return $dirty && $error ? false : null;
    },
    async saveSettingsClick() {
      this.showError = false;
      this.showSuccess = false;

      if (!(await this.v$.$validate())) return;

      const settings = { adminPassword: this.adminPassword };
      for (const field of FIELDS) {
        settings[field] = this[field];
      }

      this.saving = true;
      this.$store.dispatch("settings/save", settings).then(
        () => {
          this.saving = false;
          this.adminPassword = "";
          this.adminPasswordRepeat = "";
          this.v$.$reset();
          this.showSuccess = true;
        },
        () => {
          this.saving = false;
          this.showError = true;
        }
      );
    }
  }
};
</script>
