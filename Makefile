IMAGE := gamepad-tester-build
APP := gamepad-tester
.PHONY: help test build check image all
help:
	@echo "make test   Tests sur le Mac"
	@echo "make image  Préparation du SDK dans Docker"
	@echo "make build  Compilation Wii U et contrôle du paquet"
	@echo "make check  Contrôle du WUHB existant"
	@echo "make preview  Aperçus SDL et contrôles en douze langues (LANG_ID=fr)"
	@echo "make all    Tests puis compilation"
test:
	cmake -S . -B build-host
	cmake --build build-host
	ctest --test-dir build-host --output-on-failure
image:
	docker build -t $(IMAGE) .
build:
	@docker image inspect $(IMAGE) >/dev/null 2>&1 || $(MAKE) image
	docker run --rm --network none -v "$(CURDIR):/src" -w /src $(IMAGE) sh -ec 'cmake -S . -B build-wiiu -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/WiiU.cmake -DCMAKE_BUILD_TYPE=Release && cmake --build build-wiiu -j4 && cmake --install build-wiiu --prefix dist'
	$(MAKE) check
check:
	python3 tests/check.py dist/wiiu/apps/$(APP)/$(APP).wuhb build-wiiu/$(APP).rpx
all: test
	$(MAKE) build

.PHONY: preview
LANG_ID ?= fr
preview:
	docker build -t $(IMAGE)-preview - < preview/Dockerfile
	mkdir -p build-host/preview
	docker run --rm --network none -v "$(CURDIR):/src:ro" -v "$(CURDIR)/build-host:/src/build-host" -w /src -e LANG_ID=$(LANG_ID) $(IMAGE)-preview sh -ec 'cmake -S . -B build-host/preview-build -DPREVIEW=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build-host/preview-build --target preview -j4 && build-host/preview-build/preview'
