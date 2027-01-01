<template>
  <div>
    <b-button
      variant="warning"
      class="w-100"
      :disabled="state == 'requesting' || state == 'restarting'"
      @click="start"
    >{{ t('restart') }}</b-button>
    <p v-if="state == 'restarting'" class="small text-body-secondary mt-2 mb-0">{{ t('restarting') }}</p>
    <b-alert variant="danger" :model-value="state == 'error'" class="mt-2 mb-0">{{ t('error') }}</b-alert>
    <b-alert variant="warning" :model-value="state == 'timeout'" class="mt-2 mb-0">{{ t('timeout') }}</b-alert>
  </div>
</template>

<script>
import { useI18n } from "vue-i18n";
import Axios from "axios";

const POLL_INTERVAL_MS = 1500;
const POLL_TIMEOUT_MS = 1200;
const ASSUME_RESTARTED_AFTER_MS = 30000;
const GIVE_UP_AFTER_MS = 120000;

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

// plain fetch, so the axios 401 handling does not interfere while the device is down
async function isReachable() {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), POLL_TIMEOUT_MS);
  try {
    const response = await fetch("/sysinfo.json", { cache: "no-store", signal: controller.signal });
    return response.ok;
  } catch (e) {
    return false;
  } finally {
    clearTimeout(timer);
  }
}

export default {
  name: "Restart",
  setup() {
    const { t } = useI18n({
      messages: {
        de: {
          restart: "Jetzt neu starten",
          restarting: "Das System startet neu, die Seite wird danach automatisch neu geladen …",
          error: "Der Neustart konnte nicht ausgelöst werden.",
          timeout: "Das System ist nach dem Neustart noch nicht erreichbar. Bitte laden Sie die Seite später neu."
        },
        en: {
          restart: "Restart now",
          restarting: "The system is restarting, the page will reload automatically …",
          error: "The restart could not be triggered.",
          timeout: "The system is not reachable after the restart yet. Please reload the page later."
        }
      }
    });
    return { t };
  },
  data() {
    return { state: "idle" };
  },
  methods: {
    async start() {
      if (this.state == "requesting" || this.state == "restarting") return;

      this.state = "requesting";
      try {
        await Axios.post("/restart.json", {});
      } catch (e) {
        this.state = "error";
        return;
      }

      this.state = "restarting";
      const started = Date.now();
      let wentDown = false;

      await sleep(2000);
      while (Date.now() - started < GIVE_UP_AFTER_MS) {
        const reachable = await isReachable();
        if (!reachable) {
          wentDown = true;
        } else if (wentDown || Date.now() - started > ASSUME_RESTARTED_AFTER_MS) {
          // the session token is lost with the restart
          this.$store.commit("login/logout");
          window.location.assign("/");
          return;
        }
        await sleep(POLL_INTERVAL_MS);
      }

      this.state = "timeout";
    }
  }
};
</script>
