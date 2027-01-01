<template>
  <b-card
    :header="t('title')"
    header-tag="h6"
    header-bg-variant="secondary"
    header-text-variant="white"
    class="mb-3"
  >
    <b-form @submit.stop.prevent>
      <b-form-group v-if="sysInfo.authenticated" :label="t('serial')" label-cols-sm="4">
        <b-form-input type="text" :model-value="sysInfo.serial" disabled></b-form-input>
      </b-form-group>
      <b-form-group :label="t('cpuUsage')" label-cols-sm="4">
        <usage-bar :value="sysInfo.cpuUsage"></usage-bar>
      </b-form-group>
      <b-form-group :label="t('memoryUsage')" label-cols-sm="4">
        <usage-bar :value="sysInfo.memoryUsage"></usage-bar>
      </b-form-group>
      <b-form-group v-if="sysInfo.authenticated" :label="t('rawUartRemoteAddress')" label-cols-sm="4">
        <b-form-input type="text" :model-value="sysInfo.rawUartRemoteAddress" disabled></b-form-input>
      </b-form-group>
      <b-form-group :label="t('radioModuleType')" label-cols-sm="4">
        <b-form-input type="text" :model-value="sysInfo.radioModuleType" disabled></b-form-input>
      </b-form-group>
      <template v-if="sysInfo.authenticated">
        <b-form-group :label="t('radioModuleSerial')" label-cols-sm="4">
          <b-form-input type="text" :model-value="sysInfo.radioModuleSerial" disabled></b-form-input>
        </b-form-group>
        <b-form-group :label="t('radioModuleBidCosRadioMAC')" label-cols-sm="4">
          <b-form-input type="text" :model-value="sysInfo.radioModuleBidCosRadioMAC" disabled></b-form-input>
        </b-form-group>
        <b-form-group :label="t('radioModuleHmIPRadioMAC')" label-cols-sm="4">
          <b-form-input type="text" :model-value="sysInfo.radioModuleHmIPRadioMAC" disabled></b-form-input>
        </b-form-group>
        <b-form-group :label="t('radioModuleSGTIN')" label-cols-sm="4">
          <b-form-input type="text" :model-value="sysInfo.radioModuleSGTIN" disabled></b-form-input>
        </b-form-group>
      </template>
      <p v-else class="text-body-secondary small mb-0">
        <router-link to="/login?redirect=/">{{ t('loginForDetails') }}</router-link>
      </p>
    </b-form>
  </b-card>
</template>

<script>
import { useI18n } from "vue-i18n";
import UsageBar from "./usagebar.vue";

export default {
  name: "SysInfo",
  components: {
    UsageBar
  },
  setup() {
    const { t } = useI18n({
      messages: {
        de: {
          title: "Systeminformationen",
          serial: "Seriennummer",
          cpuUsage: "CPU Auslastung",
          memoryUsage: "Speicherauslastung",
          rawUartRemoteAddress: "Verbunden mit",
          radioModuleType: "Funkmodultyp",
          radioModuleSerial: "Seriennummer",
          radioModuleBidCosRadioMAC: "Funkadresse (BidCos)",
          radioModuleHmIPRadioMAC: "Funkadresse (HmIP)",
          radioModuleSGTIN: "SGTIN",
          loginForDetails: "Anmelden, um Seriennummern, Funkadressen und die verbundene CCU anzuzeigen"
        },
        en: {
          title: "System information",
          serial: "Serial number",
          cpuUsage: "CPU usage",
          memoryUsage: "Memory usage",
          rawUartRemoteAddress: "Connected with",
          radioModuleType: "Radio module type",
          radioModuleSerial: "Serial number",
          radioModuleBidCosRadioMAC: "Radio address (BidCos)",
          radioModuleHmIPRadioMAC: "Radio address (HmIP)",
          radioModuleSGTIN: "SGTIN",
          loginForDetails: "Log in to show serial numbers, radio addresses and the connected CCU"
        }
      }
    });
    return { t };
  },
  computed: {
    sysInfo() {
      return this.$store.state.sysInfo;
    }
  },
  created() {
    this.$store.dispatch("sysInfo/update").catch(() => {});
    this.updateTimer = setInterval(() => {
      this.$store.dispatch("sysInfo/update").catch(() => {});
    }, 1000);
  },
  beforeUnmount() {
    clearInterval(this.updateTimer);
  }
};
</script>
