# LimitRun — 자원 제한 명령 실행기

Linux에서 외부 명령을 지정된 CPU 시간, 개별 파일 크기 및 파일 디스크립터(FD) 한도 내에서 실행하는 C 시스템 도구입니다.
자식 프로세스에 자원 제한을 적용하고, 종료 코드나 시그널을 보고하며 잘못된 입력과 실행 중 종료를 처리합니다.

## 실행 환경

- Oracle VirtualBox의 Ubuntu Linux (개발·시연 환경)
- C11, GCC, POSIX/Linux 시스템 호출
- DB, 외부 라이브러리, 접속 정보 불필요
- GCC 및 Ubuntu 버전의 정확한 번호는 시연 자료에 기록되지 않았습니다. `gcc --version`, `lsb_release -ds`로 확인할 수 있습니다.

## 빌드 및 실행

Ubuntu에서 GCC가 없으면 먼저 설치합니다.

```bash
sudo apt update
sudo apt install build-essential
```

저장소의 루트에서 실행합니다.

```bash
cd src
gcc -Wall -Wextra -std=c11 limitrun.c -o limitrun
gcc -Wall -Wextra -std=c11 cpu_test.c -o cpu_test
gcc -Wall -Wextra -std=c11 file_test.c -o file_test
gcc -Wall -Wextra -std=c11 fd_test.c -o fd_test
```

사용법: `./limitrun [-c seconds] [-f bytes] [-n count] -- command [args...]`
최소 한 가지 제한 옵션과 실행 명령이 필요합니다. CPU는 실제 경과 시간이 아니라 CPU 사용 시간이며, 파일 크기는 개별 파일 기준입니다.

## 시연 및 결과 검증

이하 명령은 모두 `src/`에서 실행합니다.

| 상황 | 명령 | 기대 결과 |
|---|---|---|
| 정상 실행 | `./limitrun -c 3 -f 10240 -n 32 -- /bin/echo Hello` | Hello, 종료 코드 0 |
| CPU 제한 | `./limitrun -c 2 -- ./cpu_test` | SIGXCPU(24), CPU limit |
| 파일 크기 제한 | `./limitrun -f 1024 -- ./file_test` 이후 `wc -c test_output.bin` | SIGXFSZ(25), 파일 1024바이트 |
| FD 제한 | `./limitrun -n 16 -- ./fd_test` | Too many open files, 13개 추가 FD, 테스트 프로그램 정상 종료 |
| 잘못된 입력 | `./limitrun -c -1 -- /bin/echo Hello` | Usage 안내, 종료 코드 2 |
| 없는 명령 | `./limitrun -c 3 -- unknown_program` | execvp 오류, 종료 코드 127 |
| 실행 도중 종료 | `./limitrun -c 10 -- /bin/sleep 30` 실행 후 Ctrl+C | SIGINT(2), 자식 회수 |
| 종료 코드 전파 | `./limitrun -c 3 -- /bin/sh -c 'exit 5'` 이후 `echo $?` | 5 |

동시 요청은 한 터미널에서 다음 명령을 실행하여 확인합니다.

```bash
./limitrun -c 3 -- /bin/sleep 5 &
./limitrun -c 1 -- ./cpu_test &
wait
```

두 실행이 독립적으로 진행됩니다. sleep은 CPU 사용 시간이 짧아 정상 종료하고 cpu_test는 제한에 도달해 종료됩니다. 출력 순서와 PID는 달라질 수 있습니다.

프로세스 생성·회수 확인:

```bash
./limitrun -c 3 -- /bin/sleep 20 &
ps -o pid,ppid,stat,cmd -C limitrun -C sleep
wait
ps -o pid,ppid,stat,cmd -C limitrun -C sleep
```

실행 중 부모·자식 PID 관계를 확인하고, 종료 후 해당 프로세스가 사라졌는지 확인합니다. 다른 작업의 sleep 프로세스가 표시될 수 있습니다.

테스트 생성 파일 정리:

```bash
rm -f test_output.bin
```

## 구현 구조

입력 검증 → fork() → 자식의 setrlimit() 및 execvp() → 부모의 waitpid() → 결과 출력.
SIGINT/SIGTERM을 직접 생성한 자식에게 전달하며, waitpid()의 EINTR은 재시도합니다.
DB와 공유 메모리를 사용하지 않아 DB 트랜잭션·롤백은 적용되지 않습니다. 전체 자식 프로세스 그룹 관리나 보안 격리를 제공하지 않습니다.

## 문서 및 발표 자료

- [사용자 시나리오](docs/LimitRun_user-scenario.md)
- [시스템 명세](docs/LimitRun_spec.xlsx)
- [최종 보고서 PDF](docs/LimitRun_report.pdf)
- [LaTeX 원본](docs/LimitRun_report.tex)
- [발표 자료 (PPTX)](slides/LimitRun_presentation.pptx)

보고서 재컴파일: `cd docs` 후 `xelatex LimitRun_report.tex`를 두 번 실행합니다. Overleaf에서는 docs 안의 파일과 images 폴더를 함께 업로드하고 XeLaTeX를 선택합니다.

## 시연 동영상

- 최종 시연 동영상 링크: (https://drive.google.com/file/d/114TGQSCDLk1wE5SfkI-cSqcZ-ZEiSyYM/view?usp=drive_link)


## 제출용 개인정보 처리

발표 자료 및 결과 캡처는 기존 시연 자료를 사용하며, 발표자 실명과 터미널 계정 이름을 가렸습니다.
