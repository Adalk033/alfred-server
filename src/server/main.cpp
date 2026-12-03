#include "alfred/inference_service.h"
#include "alfred/logger.h"
#include <filesystem>
#include <iostream>
#include <csignal>
#include <thread>

namespace {volatile std::sig_atomic_t stopped=0;void on_signal(int){stopped=1;}}
int main(int argc,char** argv){
    try{
        alfred::LocalInferenceService service;
        service.defaults.n_ctx=4096;service.defaults.n_gpu_layers=99;service.defaults.n_batch=512;service.defaults.n_ubatch=256;service.defaults.max_tokens=512;
        int port=8080;std::string host="127.0.0.1";
        for(int i=1;i<argc;++i){std::string arg=argv[i];
            if(arg=="serve")continue;
            if(arg=="--help"){std::cout<<"alfred-server serve [--port N] [--backend cuda|cpu] [--model local/id=absolute.gguf]\n";return 0;}
            if(i+1>=argc)throw std::runtime_error("Missing argument");std::string value=argv[++i];
            if(arg=="--port")port=std::stoi(value);
            else if(arg=="--host")host=value;
            else if(arg=="--backend"){if(value!="cuda"&&value!="cpu")throw std::runtime_error("Invalid backend");service.defaults.n_gpu_layers=value=="cpu"?0:99;}
            else if(arg=="--model"){
                const auto split=value.find('=');if(split==std::string::npos)throw std::runtime_error("Use --model local/id=absolute.gguf");
                auto config=service.defaults;config.model_path=value.substr(split+1);if(!std::filesystem::path(config.model_path).is_absolute())throw std::runtime_error("Model path must be absolute");
                service.register_model({value.substr(0,split),config});
            }else throw std::runtime_error("Unknown option");
        }
        if(host!="127.0.0.1"&&host!="::1")throw std::runtime_error("Only loopback is enabled until trusted TLS is configured");
        if(port<1||port>65535)throw std::runtime_error("Invalid port");
        const char* env=std::getenv("ALFRED_BOOTSTRAP_TOKEN");if(!env||std::string_view(env).size()<32)throw std::runtime_error("Set a random ALFRED_BOOTSTRAP_TOKEN (temporary phase 3 bootstrap)");
        const std::string token=env;
        httplib::Server http;http.set_payload_max_length(4*1024*1024);http.set_read_timeout(30);http.set_write_timeout(120);
        http.set_pre_routing_handler([token](const httplib::Request& req,httplib::Response& res){
            if(req.path=="/health")return httplib::Server::HandlerResponse::Unhandled;
            if(req.get_header_value("Authorization")!="Bearer "+token){res.status=401;res.set_content(alfred::inference_error(alfred::RequestError("A valid Bearer key is required",{},"invalid_api_key",401)).dump(),"application/json");return httplib::Server::HandlerResponse::Handled;}
            return httplib::Server::HandlerResponse::Unhandled;
        });
        http.Get("/health",[](const httplib::Request&,httplib::Response& res){res.set_content(R"({"status":"healthy"})","application/json");});
        http.Get("/ready",[](const httplib::Request&,httplib::Response& res){res.set_content(R"({"status":"ready"})","application/json");});
        alfred::register_inference_endpoints(http,service);
        http.set_error_handler([](const httplib::Request&,httplib::Response& res){if(res.body.empty())res.set_content(alfred::inference_error(alfred::RequestError("Route not found",{},"not_found",res.status)).dump(),"application/json");});
        std::signal(SIGINT,on_signal);std::signal(SIGTERM,on_signal);
        if(http.bind_to_port(host,port)<=0)throw std::runtime_error("Could not bind listener");
        std::cout<<"Alfred Server listening on loopback port "<<port<<std::endl;
        std::thread monitor([&]{while(!stopped)std::this_thread::sleep_for(std::chrono::milliseconds(50));http.stop();});
        http.listen_after_bind();stopped=1;monitor.join();service.unload();return 0;
    }catch(const std::exception& error){std::cerr<<"Server: "<<error.what()<<'\n';return 1;}
}
