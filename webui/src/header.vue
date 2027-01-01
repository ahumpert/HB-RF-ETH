<template>
  <nav class="navbar navbar-expand-sm bg-primary mb-3 mt-3 rounded" data-bs-theme="dark">
    <div class="container-fluid">
      <span class="navbar-brand h1 mb-0 fw-bold">HB-RF-ETH</span>
      <button
        class="navbar-toggler"
        type="button"
        aria-controls="nav-collapse"
        :aria-expanded="expanded ? 'true' : 'false'"
        @click="expanded = !expanded"
      >
        <span class="navbar-toggler-icon"></span>
      </button>
      <div id="nav-collapse" class="collapse navbar-collapse" :class="{ show: expanded }">
        <ul class="navbar-nav">
          <li class="nav-item"><router-link class="nav-link" to="/" @click="expanded = false">{{ t('home') }}</router-link></li>
          <li class="nav-item"><router-link class="nav-link" to="/settings" @click="expanded = false">{{ t('settings') }}</router-link></li>
          <li class="nav-item"><router-link class="nav-link" to="/firmware" @click="expanded = false">{{ t('firmware') }}</router-link></li>
          <li class="nav-item"><router-link class="nav-link" to="/about" @click="expanded = false">{{ t('about') }}</router-link></li>
        </ul>
        <div v-if="$store.state.login.isLoggedIn" class="ms-auto">
          <button type="button" class="btn btn-sm btn-outline-light" @click.prevent="logout">{{ t('logout') }}</button>
        </div>
      </div>
    </div>
  </nav>
</template>

<script>
import { useI18n } from "vue-i18n";

export default {
  name: "Header",
  setup() {
    const { t } = useI18n({
      messages: {
        de: {
          home: "Status",
          settings: "Einstellungen",
          firmware: "Firmware",
          about: "Über",
          logout: "Abmelden",
        },
        en: {
          home: "Home",
          settings: "Settings",
          firmware: "Firmware",
          about: "About",
          logout: "Logout",
        }
      }
    });
    return { t };
  },
  data() {
    return { expanded: false };
  },
  methods: {
    logout() {
      this.$store.dispatch("login/logout");
      this.$router.go(0);
    }
  }
};
</script>
