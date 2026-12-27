import type { IListItem } from '@/types';
import type { IStorageBrowser, IStorageFile, IStorageFolder, TStorageAction } from 'vuesp-components/storage';
import type { IStorageAdapter } from '@/types/storage';

import { computed, ref } from 'vue';

import { useConnection } from '@/composables/useConnection';
import { useLocale } from '@/composables/useLocale';
import { copyStorage, onStorageReload, reloadStorages, STORAGE_DRAG_MIME, type IStorageDrag } from '@/composables/storage/useStorageTransfer';
import { resolveMoveTarget } from '@/composables/storage/paths';
import { reconcileSelection, selectAllFiles, storageArchiveName, toggleSelection } from '@/utils/storage';
import { createZip, MAX_ZIP_BYTES } from '@/utils/zip';

interface IMovePlan {
  file: IStorageFile;
  from: string;
  to: string;
}

// Per-entry local + central directory headers; file names stay short.
const ZIP_ENTRY_OVERHEAD = 256;

const saveArchive = (data: Uint8Array<ArrayBuffer>, name: string) => {
  const blob = new Blob([data], { type: 'application/zip' });
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = name;
  document.body.appendChild(link);
  link.click();
  link.remove();
  window.setTimeout(() => URL.revokeObjectURL(url), 0);
};

export const useStorageBrowser = (adapter: IStorageAdapter): IStorageBrowser => {
  const { $t } = useLocale();
  const { onDialog } = useConnection();

  const path = ref<string[]>([adapter.root]);
  const files = ref<IStorageFile[]>([]);
  const loading = ref(false);
  const selection = ref<string[]>([]);

  let sequence = 0;
  let isBusy = false;

  const clearSelection = () => {
    selection.value = [];
  };

  const selectedFiles = computed(() => files.value.filter((file) => selection.value.includes(file.name)));

  const toggleSelect = (file: IStorageFile, selected?: boolean) => {
    if (!files.value.some((item) => item.name === file.name)) return;
    selection.value = toggleSelection(selection.value, file.name, selected);
  };

  const selectAll = () => {
    selection.value = selectAllFiles(files.value);
  };

  const reset = () => {
    sequence++;
    path.value = [adapter.root];
    files.value = [];
    loading.value = false;
    clearSelection();
  };

  const load = async () => {
    const token = ++sequence;
    files.value = [];
    loading.value = true;
    try {
      await adapter.load(path.value, {
        onFile: (file) => {
          if (token === sequence) files.value.push(file);
        },
      });
      if (token === sequence) {
        selection.value = reconcileSelection(selection.value, files.value);
      }
    } finally {
      if (token === sequence) loading.value = false;
    }
  };

  const navigate = (index: number) => {
    if (path.value.length <= index + 1) return;
    path.value = path.value.slice(0, index + 1);
    clearSelection();
    void load();
  };

  const open = (file: IStorageFile) => {
    if (file.isDir) {
      path.value.push(file.name);
      clearSelection();
      void load();
      return;
    }
    if (!file.isFile) return;
    if (!adapter.canUse.value) {
      const message = adapter.disabledMessage?.value;
      if (message) onDialog({ value: true, message });
      return;
    }
    window.open(adapter.fileUrl(path.value, file, true), '_blank', 'noopener,noreferrer');
  };

  const doFormat = async (fatType?: 16 | 32) => {
    const ok = await adapter.format(fatType);
    if (!ok) {
      onDialog({ value: true, message: $t('storage.formatError') });
      return;
    }
    reset();
    await load();
  };

  const action = (value: TStorageAction) => {
    if (value === 'reload') {
      void load();
      return;
    }
    if (value === 'format') {
      onDialog({ value: true, message: $t(adapter.formatConfirm), callback: () => void doFormat() });
      return;
    }
    if (value === 'format16' || value === 'format32') {
      const fatType = value === 'format32' ? 32 : 16;
      const option = adapter.formatOptions?.value.find((item) => item.fat === fatType);
      if (option && !option.available) {
        if (option.reason) onDialog({ value: true, message: option.reason });
        return;
      }
      onDialog({
        value: true,
        message: $t(adapter.formatConfirm, { fat: fatType }),
        callback: () => void doFormat(fatType),
      });
    }
  };

  const doRemove = async (file: IStorageFile) => {
    const currentPath = [...path.value];
    const ok = await adapter.remove(currentPath, file);
    if (ok) {
      files.value = files.value.filter((item) => item.name !== file.name);
      selection.value = selection.value.filter((name) => name !== file.name);
    }
  };

  const doRemoveMany = async (targets: IStorageFile[], currentPath: string[]) => {
    if (isBusy) return;
    isBusy = true;
    const removed: string[] = [];
    const failed: string[] = [];
    try {
      for (const file of targets) {
        const ok = await adapter.remove(currentPath, file);
        if (ok) removed.push(file.name);
        else failed.push(file.name);
      }
    } finally {
      isBusy = false;
    }

    if (removed.length) {
      const removedNames = new Set(removed);
      files.value = files.value.filter((item) => !removedNames.has(item.name));
      selection.value = selection.value.filter((name) => !removedNames.has(name));
      await load();
    }
    if (failed.length) {
      onDialog({
        value: true,
        message: $t('storage.removePartialError', { count: failed.length }),
      });
    } else {
      clearSelection();
    }
  };

  const removeSelected = () => {
    const targets = [...selectedFiles.value];
    if (!targets.length) return;
    const currentPath = [...path.value];
    const hasWww = targets.some((file) => adapter.filePath(currentPath, file).includes('www'));
    const key = hasWww ? 'storage.removeSelectedWww' : 'storage.removeSelectedConfirm';
    onDialog({
      value: true,
      message: $t(key, { count: targets.length }),
      callback: () => void doRemoveMany(targets, currentPath),
    });
  };

  const doMoveMany = async (plans: IMovePlan[], currentPath: string[]) => {
    if (isBusy) return;
    isBusy = true;
    const moved: string[] = [];
    const failed: string[] = [];
    try {
      for (const plan of plans) {
        const ok = await adapter.move(plan.from, plan.to);
        if (ok) moved.push(plan.file.name);
        else failed.push(plan.file.name);
      }
    } finally {
      isBusy = false;
    }

    if (moved.length) {
      const movedNames = new Set(moved);
      files.value = files.value.filter((item) => !movedNames.has(item.name));
      selection.value = selection.value.filter((name) => !movedNames.has(name));
      if (path.value.join('/') === currentPath.join('/')) await load();
    }
    if (failed.length) {
      onDialog({
        value: true,
        message: $t('storage.movePartialError', { count: failed.length }),
      });
    } else {
      clearSelection();
    }
  };

  const moveSelected = (targetPath: string[]) => {
    const targets = [...selectedFiles.value];
    if (!targets.length) return;
    const currentPath = [...path.value];

    const plans: IMovePlan[] = [];
    for (const file of targets) {
      const state = resolveMoveTarget([...currentPath, file.name], targetPath, file.isDir);
      if (state === 'invalid') {
        onDialog({ value: true, message: $t('storage.moveInvalid') });
        return;
      }
      if (state === 'same') continue;
      plans.push({
        file,
        from: adapter.filePath(currentPath, file),
        to: `${adapter.dirPath(targetPath)}${file.name}`,
      });
    }
    if (!plans.length) return;

    const label = targetPath.length > 1 ? `/${targetPath.slice(1).join('/')}` : '/';
    onDialog({
      value: true,
      message: $t('storage.moveSelectedConfirm', { count: plans.length, path: label }),
      callback: () => void doMoveMany(plans, currentPath),
    });
  };

  const downloadSelected = async () => {
    const targets = selectedFiles.value.filter((file) => file.isFile);
    if (!targets.length) {
      onDialog({ value: true, message: $t('storage.downloadEmpty') });
      return;
    }
    const total = targets.reduce(
      (sum, file) => sum + (Number(file.size) || 0) + ZIP_ENTRY_OVERHEAD,
      0
    );
    if (total > MAX_ZIP_BYTES) {
      onDialog({ value: true, message: $t('storage.downloadTooBig') });
      return;
    }
    if (isBusy) return;
    isBusy = true;

    const currentPath = [...path.value];
    try {
      const entries: { name: string; data: Uint8Array }[] = [];
      // createZip copies bytes into its own buffer, so fetched views are fine.
      for (const file of targets) {
        const response = await fetch(adapter.fileUrl(currentPath, file, true));
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        entries.push({ name: file.name, data: new Uint8Array(await response.arrayBuffer()) });
      }
      const archive = createZip(entries);
      saveArchive(archive, storageArchiveName(currentPath, adapter.source));
    } catch (error) {
      console.warn('[storage] failed to download selection', error);
      onDialog({ value: true, message: $t('storage.downloadError') });
    } finally {
      isBusy = false;
    }
  };

  const listFolders = async (targetPath: string[]): Promise<IStorageFolder[]> => {
    if (!adapter.canUse.value) return [];
    const entries: IStorageFile[] = [];
    await adapter.load(targetPath, { onFile: (file) => entries.push(file) });
    return entries
      .filter((file) => file.isDir)
      .map((file) => ({ name: file.name, path: [...targetPath, file.name] }))
      .sort((a, b) => a.name.localeCompare(b.name));
  };

  const fileAction = (file: IStorageFile, value: TStorageAction) => {
    if (value === 'download') {
      adapter.download(path.value, file);
      return;
    }
    if (value === 'remove') {
      const confirm = adapter.confirmRemove(path.value, file);
      if (confirm) {
        onDialog({ value: true, message: $t(confirm, { name: file.name }), callback: () => void doRemove(file) });
      } else {
        void doRemove(file);
      }
    }
  };

  const upload = async (list: FileList) => {
    if (!adapter.canUse.value) {
      const message = adapter.disabledMessage?.value;
      if (message) onDialog({ value: true, message });
      return;
    }

    const uploaded = await adapter.upload(path.value, list);
    if (!uploaded?.length) return;

    const names = new Set(uploaded.map((file) => file.name));
    files.value = [...files.value.filter((file) => !names.has(file.name)), ...uploaded];
    clearSelection();
  };

  const createFolder = async (name: string): Promise<boolean> => {
    if (!adapter.canUse.value) {
      const message = adapter.disabledMessage?.value;
      if (message) onDialog({ value: true, message });
      return false;
    }

    const duplicate = files.value.some((file) => file.name.toLowerCase() === name.toLowerCase());
    if (duplicate) {
      onDialog({ value: true, message: $t('storage.exists') });
      return false;
    }

    const ok = await adapter.createFolder(path.value, name);
    if (!ok) return false;
    files.value = [...files.value, { name, size: 0, isDir: true, isFile: false }];
    return true;
  };

  const dragStart = (event: DragEvent, file: IStorageFile) => {
    const drag: IStorageDrag = {
      source: adapter.source,
      path: adapter.filePath(path.value, file),
      name: file.name,
      isDir: file.isDir,
    };
    event.dataTransfer?.setData(STORAGE_DRAG_MIME, JSON.stringify(drag));
    if (event.dataTransfer) event.dataTransfer.effectAllowed = 'copy';
  };

  const drop = async (event: DragEvent, target?: IStorageFile) => {
    if (!adapter.canUse.value) {
      const message = adapter.disabledMessage?.value;
      if (message) onDialog({ value: true, message });
      return;
    }

    const raw = event.dataTransfer?.getData(STORAGE_DRAG_MIME);
    if (!raw) return;

    let drag: IStorageDrag;
    try {
      drag = JSON.parse(raw) as IStorageDrag;
    } catch {
      return;
    }

    if (drag.source === adapter.source) {
      if (!target?.isDir) return;

      const from = drag.path;
      const folder = adapter.filePath(path.value, target);
      const to = `${folder}/${drag.name}`;
      if (from === to) return;
      if (drag.isDir && (to === from || to.startsWith(`${from}/`))) return;

      const moved = await adapter.move(from, to);
      if (!moved) {
        onDialog({ value: true, message: $t('storage.moveError') });
        return;
      }
      files.value = files.value.filter((item) => item.name !== drag.name);
      selection.value = selection.value.filter((name) => name !== drag.name);
      return;
    }

    const dir = target?.isDir ? adapter.filePath(path.value, target) : adapter.dirPath(path.value);
    const ok = await copyStorage(drag, { source: adapter.source, dir });
    if (ok) {
      reloadStorages();
    } else {
      onDialog({ value: true, message: $t('storage.copyError') });
    }
  };

  const mainMenu = computed<IListItem<TStorageAction>[]>(() => {
    const items: IListItem<TStorageAction>[] = [];
    if (adapter.canUse.value) {
      items.push({ name: $t('storage.createFolder'), value: 'mkdir' });
      items.push({ name: $t('upload'), value: 'upload' });
    }
    items.push({ name: $t('reload'), value: 'reload' });
    if (adapter.canFormat.value) {
      if (adapter.formatOptions) {
        for (const option of adapter.formatOptions.value) {
          items.push({
            name: option.label,
            value: option.fat === 32 ? 'format32' : 'format16',
          });
        }
      } else {
        items.push({ name: $t('format'), value: 'format' });
      }
    }
    return items;
  });

  const fileMenu = (file: IStorageFile): IListItem<TStorageAction>[] => [
    ...(file.isDir ? [] : [{ name: $t('download'), value: 'download' as TStorageAction }]),
    { name: $t('remove'), value: 'remove' },
  ];

  onStorageReload(() => void load());
  adapter.init?.({ files, path, refresh: load, reset });

  return {
    source: adapter.source,
    title: adapter.title,
    path,
    files,
    loading,
    emptyText: adapter.emptyText,
    used: adapter.used,
    total: adapter.total,
    mainMenu,
    fileMenu,
    selection,
    selectedFiles,
    toggleSelect,
    selectAll,
    clearSelection,
    downloadSelected,
    removeSelected,
    moveSelected,
    listFolders,
    refresh: load,
    navigate,
    open,
    action,
    fileAction,
    upload,
    createFolder,
    dragStart,
    drop,
  };
};
