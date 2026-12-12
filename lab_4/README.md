# Лабораторная работа №4 (Docker + Ubuntu)

Родитель отображает открытый файл в память (`mmap`, `MAP_SHARED`) и запускает
отдельную дочернюю программу. Тот же файл передаётся дочернему процессу через
стандартный ввод и отображается в его адресное пространство; дочерний процесс
считает суммы непосредственно из отображения. Стандартный вывод дочернего
процесса перенаправлен в pipe, который читает родитель.

## Сборка образа

Из папки `lab_3` выполните:

```powershell
docker build -t lab4-sum .
```

## Обычный запуск в Ubuntu-контейнере

Интерактивный запуск:

```powershell
docker run --rm -it lab4-sum
```

После приглашения введите `input.txt`.

Неинтерактивный запуск:

```powershell
echo input.txt | docker run --rm -i lab4-sum
```

Формат файла — произвольное количество строк вида:

```text
1 2 3
10 -4 2
100 -1 25
```

## Запуск под strace

Создайте папку для отчёта и запустите контейнер с пробросом папки:

```powershell
New-Item -ItemType Directory -Force trace | Out-Null
echo input.txt | docker run --rm -i `
  -v "${PWD}\trace:/trace" `
  --entrypoint strace `
  lab4-sum `
  -f -o /trace/lab4.strace `
  -e trace=openat,close,read,write,pipe,pipe2,dup2,clone,fork,execve,wait4,fstat,newfstatat,mmap,munmap `
  ./build/lab4_parent
```

Результат трассировки сохранится в `lab_3\trace\lab4.strace`.
