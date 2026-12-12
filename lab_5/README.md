# Лабораторная работа №5 — динамические библиотеки

Вариант 2 реализует только контракт производной:

```c
float Derivative(float A, float deltaX);
```

Для `f(x) = cos(x)` созданы две реализации:

1. `libimplementation1.so` использует прямую разность:
   `(cos(A + deltaX) - cos(A)) / deltaX`.
2. `libimplementation2.so` использует центральную разность:
   `(cos(A + deltaX) - cos(A - deltaX)) / (2 * deltaX)`.

Обе библиотеки экспортируют один и тот же символ `Derivative`, объявленный в
`include/contracts.h`. Некорректные или не конечные входные значения, а также
`deltaX <= 0` приводят к `NAN` и отображаются CLI как ошибка вычисления.

## Сборка Docker-образа

Из папки `lab_5`:

```powershell
docker build -t lab5-dynamic .
```

## Программа №2: загрузка во время исполнения

```powershell
docker run --rm -it lab5-dynamic
```

Ввод:

```text
2 0.5 0.001
0
2 0.5 0.001
```

## Трассировка через strace

Команда запускает программу №2, переключает реализацию и сохраняет трассу
системных вызовов в `trace\lab5.strace`:

```powershell
New-Item -ItemType Directory -Force trace | Out-Null
@('2 0.5 0.1', '0', '2 0.5 0.1') |
  docker run --rm -i `
  -v "${PWD}\trace:/trace" `
  --entrypoint strace lab5-dynamic `
  -f -o /trace/lab5.strace `
  -e trace=openat,mmap,munmap,close,write,read `
  ./runtime_app
```

В `openat` будут обращения к `./libimplementation1.so` и
`./libimplementation2.so`, а следующие за ними `mmap` покажут отображение
библиотек в память процесса.
