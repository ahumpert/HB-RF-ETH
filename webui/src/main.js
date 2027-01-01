import { createApp } from 'vue'
import { createStore } from 'vuex'
import { createRouter, createWebHistory } from 'vue-router'
import { createI18n } from 'vue-i18n'
import Axios from 'axios'

import {
  createBootstrap,
  BAlert,
  BButton,
  BCard,
  BForm,
  BFormCheckbox,
  BFormGroup,
  BFormInput,
  BFormRadio,
  BFormRadioGroup,
  BFormSelect,
  BFormSelectOption,
  BInputGroup,
  BListGroup,
  BListGroupItem
} from 'bootstrap-vue-next'

import 'bootstrap/dist/css/bootstrap.css'
import 'bootstrap-vue-next/dist/bootstrap-vue-next.css'

import App from './app.vue'
import Home from './home.vue'
import Settings from "./settings.vue";
import FirmwareUpdate from "./firmwareupdate.vue";
import Login from './login.vue'
import About from './about.vue'

const moduleLogin = {
  namespaced: true,
  state: () => ({
    isLoggedIn: localStorage.getItem("hb-rf-eth-pw") != null,
    token: localStorage.getItem("hb-rf-eth-pw")
  }),
  mutations: {
    login(state, token) {
      localStorage.setItem("hb-rf-eth-pw", token);
      state.token = token;
      state.isLoggedIn = true;
    },
    logout(state) {
      state.isLoggedIn = false;
      localStorage.removeItem("hb-rf-eth-pw");
      state.token = "";
    },
  },
  actions: {
    tryLogin(context, password) {
      return new Promise((resolve, reject) => {
        Axios
          .post("/login.json", { password: password })
          .then(
            response => {
              if (response.data.isAuthenticated) {
                context.commit("login", response.data.token);

                resolve();
              } else {
                reject();
              }
            },
            () => {
              reject();
            })
      });
    },
    logout(context) {
      context.commit("logout");
    }
  }
};

const moduleSysInfo = {
  namespaced: true,
  state: () => ({
    authenticated: false,
    serial: "",
    currentVersion: "",
    latestVersion: "",
    rawUartRemoteAddress: "",
    memoryUsage: 0.0,
    cpuUsage: 0.0,
    radioModuleType: "",
    radioModuleSerial: "",
    radioModuleBidCosRadioMAC: "",
    radioModuleHmIPRadioMAC: "",
    radioModuleSGTIN: ""
  }),
  mutations: {
    sysInfo(state, newState) {
      // serial numbers, radio addresses and the CCU address are only sent after login
      state.authenticated = newState.authenticated === true;
      state.serial = newState.serial || "";
      state.currentVersion = newState.currentVersion;
      state.latestVersion = newState.latestVersion;
      state.rawUartRemoteAddress = newState.rawUartRemoteAddress || "";
      state.memoryUsage = newState.memoryUsage;
      state.cpuUsage = newState.cpuUsage;
      state.radioModuleType = newState.radioModuleType;
      state.radioModuleSerial = newState.radioModuleSerial || "";
      state.radioModuleBidCosRadioMAC = newState.radioModuleBidCosRadioMAC || "";
      state.radioModuleHmIPRadioMAC = newState.radioModuleHmIPRadioMAC || "";
      state.radioModuleSGTIN = newState.radioModuleSGTIN || "";
    },
  },
  actions: {
    update(context) {
      return new Promise((resolve, reject) => {
        Axios
          .get("/sysinfo.json")
          .then(
            response => {
              context.commit("sysInfo", response.data.sysInfo);
              resolve();
            }
            ,
            () => {
              reject();
            });
      });
    }
  }
};

const moduleSettings = {
  namespaced: true,
  state: () => ({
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
  }),
  mutations: {
    settings(state, value) {
      state.hostname = value.hostname;
      state.useDHCP = value.useDHCP;
      state.localIP = value.localIP;
      state.netmask = value.netmask;
      state.gateway = value.gateway;
      state.dns1 = value.dns1;
      state.dns2 = value.dns2;
      state.timesource = value.timesource;
      state.dcfOffset = value.dcfOffset;
      state.gpsBaudrate = value.gpsBaudrate;
      state.ntpServer = value.ntpServer;
      state.ledBrightness = value.ledBrightness;
      state.checkForUpdates = value.checkForUpdates;
    },
  },
  actions: {
    load(context) {
      return new Promise((resolve, reject) => {
        Axios
          .get("/settings.json")
          .then(
            response => {
              context.commit("settings", response.data.settings);
              resolve();
            },
            () => { reject(); });
      });
    },
    save(context, settings) {
      return new Promise((resolve, reject) => {
        Axios
          .post("/settings.json", settings)
          .then(
            response => {
              context.commit("settings", response.data.settings);
              resolve();
            },
            () => { reject(); });
      });
    }
  }
};

const moduleFirmwareUpdate = {
  namespaced: true,
  state: () => ({
    progress: 0,
  }),
  mutations: {
    progress(state, value) {
      state.progress = value;
    },
  },
  actions: {
    update(context, file) {
      return new Promise((resolve, reject) => {
        context.commit("progress", 0);

        var form = new FormData();
        form.append("file", file, file.name);
        form.append("upload_file", true);

        Axios
          .post("/ota_update", form, {
            headers: {
              'Content-Type': 'multipart/form-data'
            },
            onUploadProgress: event => {
              if (event.lengthComputable) {
                context.commit("progress", Math.ceil((event.loaded || event.position) / event.total * 100));
              }
            }
          })
          .then(
            response => {
              context.commit("progress", 0);
              resolve();
            },
            (err) => {
              reject();
            });
      });
    }
  }
};

const store = createStore({
  modules: {
    login: moduleLogin,
    sysInfo: moduleSysInfo,
    settings: moduleSettings,
    firmwareUpdate: moduleFirmwareUpdate,
  }
});

const router = createRouter({
  history: createWebHistory(),
  linkExactActiveClass: 'active',
  routes: [
    { path: '/', component: Home },
    { path: '/settings', component: Settings, meta: { requiresAuth: true } },
    { path: '/firmware', component: FirmwareUpdate, meta: { requiresAuth: true } },
    { path: '/about', component: About },
    { path: '/login', component: Login },
    { path: '/:pathMatch(.*)*', redirect: '/' },
  ]
});

router.beforeEach((to, from, next) => {
  if (to.matched.some(r => r.meta.requiresAuth)) {
    if (!store.state.login.isLoggedIn) {
      next({
        path: '/login',
        query: { redirect: to.fullPath }
      })
      return;
    }
  }

  next()
});

Axios.interceptors.request.use(
  request => {
    if (store.state.login.isLoggedIn) {
      request.headers['Authorization'] = 'Token ' + store.state.login.token;
    }
    return request;
  },
  error => Promise.reject(error)
);

Axios.interceptors.response.use(
  response => { return response; },
  error => {
    if (error.response && error.response.status == 401) {
      store.dispatch("login/logout");
      router.go(0);
    }

    return Promise.reject(error);
  }
);

const i18n = createI18n({
  legacy: false,
  locale: navigator.language,
  fallbackLocale: 'en',
  missingWarn: false,
  fallbackWarn: false
});

const app = createApp(App);
app.use(store);
app.use(router);
app.use(i18n);
app.use(createBootstrap());

for (const [name, component] of Object.entries({
  BAlert, BButton, BCard, BForm, BFormCheckbox, BFormGroup, BFormInput, BFormRadio, BFormRadioGroup,
  BFormSelect, BFormSelectOption, BInputGroup, BListGroup, BListGroupItem
})) {
  app.component(name, component);
}

app.mount('#app');
